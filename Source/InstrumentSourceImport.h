#pragma once
// Offline import into the existing editable zone model. No playback map mutation.
#include "InstrumentProject.h"
namespace lsfx::instrument {
struct SourceImport { Project project; std::set<std::string> warnings; };
inline int signed16(uint16_t n){return n<32768?int(n):int(n)-65536;}
inline std::string sf2Name(const Bytes& b,size_t at){std::string n;for(size_t i=0;i<20&&b.at(at+i);++i)n+=char(b[at+i]);return asciiName(n);}
inline int bounded(SourceImport& r,double n,int lo,int hi){if(n<lo||n>hi)r.warnings.insert("Values outside editor range were limited");return sfzexport::clampRound(n,lo,hi);}
inline void fitImportedZone(SourceImport& r,Zone& z){for(const auto& p:zoneParams){bool exact=false;if(r.project.format==Format::sf2)for(int op=0;op<59;++op)if(nativeGeneratorMember(op)==p.member){exact=true;break;}z.*p.member=exact?sfzexport::clampRound(z.*p.member,p.lo,p.hi):bounded(r,z.*p.member,p.lo,p.hi);}if(!z.loopMode)z.loopStart=z.startFrame;auto before=z;clampFrames(z,r.project.samples.at(size_t(z.sample)),r.project.format);if(before.startFrame!=z.startFrame||before.endFrame!=z.endFrame||before.loopStart!=z.loopStart||before.loopEnd!=z.loopEnd||before.offsetRandom!=z.offsetRandom)r.warnings.insert("Sample or loop positions were limited to valid frames");}
inline Sample sf2PcmSample(sf2export::Source& s,size_t id){
    require(id+1<s.sh.size()/46,"Invalid SF2 sample reference");auto h=id*46;auto type=u16(s.sh,h+44);require(type==1||type==2||type==4||type==8,"Unsupported compressed or ROM sample");
    auto start=u32(s.sh,h+20),end=u32(s.sh,h+24),rate=u32(s.sh,h+36);require(start<end&&end<=s.pcm.size/2&&uint64_t(end-start)<=uint64_t((std::numeric_limits<int>::max)()-64)&&rate>=400&&rate<=384000,"Invalid SF2 sample bounds or rate");
    const int width=s.low.pos?3:2;auto size=uint64_t(end-start)*width;require(size+45<=maxSampleBytes,"SF2 sample too large");auto data=std::make_shared<Blob>();auto& b=*data;tag(b,"RIFF");add32(b,uint32_t(size+36+(size&1)));tag(b,"WAVE");tag(b,"fmt ");add32(b,16);add16(b,1);add16(b,1);add32(b,rate);add32(b,rate*width);add16(b,width);add16(b,width*8);tag(b,"data");add32(b,uint32_t(size));if(width==2)append(b,s.read(s.pcm.pos+uint64_t(start)*2,size_t(size)));else{b.reserve(size_t(size+45));for(U64 off=0;off<end-start;){auto n=size_t(std::min<U64>(32768,end-start-off));auto hi=s.read(s.pcm.pos+2*(start+off),2*n),lo=s.readLow(start+off,n);for(size_t i=0;i<n;++i){b.push_back(lo[i]);b.push_back(hi[2*i]);b.push_back(hi[2*i+1]);}off+=n;}}if(size&1)b.push_back(0);
    auto name=sf2Name(s.sh,h);if(name.empty())name="Sample "+std::to_string(id);int root=s.sh[h+40];if(root>127)root=60;return {name,"wav",data,fingerprint(b),root,int(end-start)};
}
struct ImportGenerators {std::map<int,int> gen;std::vector<Modulation> mods;};
inline void mergeImportMods(std::vector<Modulation>& dst,const std::vector<Modulation>& src,bool add){for(auto m:src){auto it=std::find_if(dst.begin(),dst.end(),[&](const auto& x){return sameModIdentity(x,m);});if(it==dst.end())dst.push_back(m);else if(add){it->amount=std::clamp(it->amount+m.amount,-32768,32767);it->transform=m.transform;}else *it=m;}}
// Preset-level mods ADD to instrument mods (or to engine defaults). Flatten the
// effective amount, without scaling modulator amounts by the EMU base gain factor.
inline void mergePresetImportMods(SourceImport& r,std::vector<Modulation>& dst,const std::vector<Modulation>& src){
    for(auto m:src){if(!validMod(m)){if(std::none_of(dst.begin(),dst.end(),[&](const auto& x){return sameModIdentity(x,m);}))dst.push_back(m);continue;}if(m.amount==0)continue;auto it=std::find_if(dst.begin(),dst.end(),[&](const auto& x){return sameModIdentity(x,m);});if(it==dst.end()){
        for(const auto& d:sf2DefaultMods)if(sameModIdentity(m,d)){m.amount=bounded(r,double(m.amount)+d.amount,-32768,32767);if(m.transform!=d.transform)r.warnings.insert("SF2 preset/default modulators with different transforms were approximated");m.transform=d.transform;break;}
        dst.push_back(m);
    }else{it->amount=bounded(r,double(it->amount)+m.amount,-32768,32767);if(it->transform!=m.transform)r.warnings.insert("SF2 preset/instrument modulators with different transforms were approximated");}}
}
inline ImportGenerators readImportBag(const Bytes& bags,const Bytes& gens,const Bytes& mods,size_t b,SourceImport& r){
    require(b+1<bags.size()/4,"Invalid SF2 bag");size_t a=u16(bags,b*4),e=u16(bags,(b+1)*4);require(a<=e&&e<=gens.size()/4,"Invalid SF2 generators");ImportGenerators x;
    for(;a<e;++a){int op=u16(gens,a*4),raw=u16(gens,a*4+2);x.gen[op]=(op==43||op==44||op==41||op==53)?raw:signed16(uint16_t(raw));}
    a=u16(bags,b*4+2);e=u16(bags,(b+1)*4+2);require(a<=e&&e<=mods.size()/10,"Invalid SF2 modulators");for(;a<e;++a){auto p=a*10;Modulation m{u16(mods,p),u16(mods,p+2),signed16(u16(mods,p+4)),u16(mods,p+6),u16(mods,p+8),false};mergeImportMods(x.mods,{m},false);if(!validMod(m))r.warnings.insert("Non-standard SF2 modulator preserved; inactive in editor preview");}return x;
}
inline ImportGenerators inheritBag(ImportGenerators global,const ImportGenerators& local){for(auto x:local.gen)global.gen[x.first]=x.second;mergeImportMods(global.mods,local.mods,false);return global;}
struct SF2ImportCache {std::map<size_t,Sample> samples;
    const Sample& get(sf2export::Source& source,size_t id){auto it=samples.find(id);if(it!=samples.end())return it->second;auto sample=sf2PcmSample(source,id);require(samples.size()<maxSamples,"SoundFont sample count limit exceeded");return samples.emplace(id,std::move(sample)).first->second;}
};
inline SourceImport importSF2Program(sf2export::Source& s,int bank,int program,SF2ImportCache& cache){
    SourceImport r;auto& p=r.project;p.format=Format::sf2;auto found=s.presets.find({bank,program});require(found!=s.presets.end(),"SF2 program not found");size_t preset=found->second;p.name=sf2Name(s.ph,preset*38);if(p.name.empty())p.name="Imported SF2";
    std::map<size_t,int> samples;ImportGenerators pgGlobal;auto pb=u16(s.ph,preset*38+24),pe=u16(s.ph,(preset+1)*38+24);require(pb<=pe&&pe<s.pb.size()/4,"Invalid SF2 preset bags");
    for(size_t bi=pb;bi<pe;++bi){auto pbLocal=readImportBag(s.pb,s.pg,s.pm,bi,r);if(!pbLocal.gen.count(41)){require(bi==pb,"Invalid SF2 global preset zone");pgGlobal=std::move(pbLocal);continue;}auto pg=inheritBag(pgGlobal,pbLocal);size_t inst=size_t(pg.gen.at(41));require(inst+1<s.ih.size()/22,"Invalid SF2 instrument reference");auto ib=u16(s.ih,inst*22+20),ie=u16(s.ih,(inst+1)*22+20);require(ib<=ie&&ie<s.ib.size()/4,"Invalid SF2 instrument bags");ImportGenerators igGlobal;
        for(size_t zi=ib;zi<ie;++zi){auto local=readImportBag(s.ib,s.ig,s.im,zi,r);if(!local.gen.count(53)){require(zi==ib,"Invalid SF2 global instrument zone");igGlobal=std::move(local);continue;}auto ig=inheritBag(igGlobal,local);auto get=[](const ImportGenerators& g,int op,int def){auto i=g.gen.find(op);return i==g.gen.end()?def:i->second;};auto value=[&](int op,int def=0){return get(ig,op,def)+get(pg,op,0);};Zone z;
            auto range=[&](int op,int& lo,int& hi){int a=get(ig,op,0x7f00),b=get(pg,op,0x7f00);lo=std::max(a&255,b&255);hi=std::min(a>>8,b>>8);};range(43,z.low,z.high);range(44,z.lowVel,z.highVel);if(z.low>z.high||z.lowVel>z.highVel||z.highVel==0)continue;z.lowVel=std::max(1,z.lowVel);
            size_t id=size_t(ig.gen.at(53));auto it=samples.find(id);if(it==samples.end()){auto sample=cache.get(s,id); // retain distinct sample headers, share immutable PCM between presets
                require(p.samples.size()<maxSamples,"Instrument sample count limit exceeded");int index=int(p.samples.size());p.samples.push_back(std::move(sample));it=samples.emplace(id,index).first;}
            z.sample=it->second;const auto& sample=p.samples[size_t(z.sample)];auto h=id*46;int64_t start=u32(s.sh,h+20),end=u32(s.sh,h+24);auto offs=[&](int a,int b)->int64_t{return int64_t(get(ig,a,0))+32768ll*get(ig,b,0);};// Match FluidSynth 2.4.4 sample-header repair and per-voice bounds.
            // All calculations use exclusive loop ends until converted to editor indices.
            auto first=std::clamp(offs(0,4),int64_t(0),int64_t(sample.frames-1));
            auto last=std::clamp(end-start-1+offs(1,12),int64_t(0),int64_t(sample.frames-1));
            if(first>last)std::swap(first,last);if(first==last)continue; // native silent voice
            z.startFrame=int(first);z.endFrame=int(last);
            int mode=get(ig,54,0)&3;z.loopMode=mode==1?1:mode==3?2:0;
            if(z.loopMode){
                int64_t l=u32(s.sh,h+28),e=u32(s.sh,h+32);if(l>e)std::swap(l,e);
                const int64_t pcmEnd=int64_t(s.pcm.size/2);
                if(l<start||l>pcmEnd)l=start;if(e<start||e>pcmEnd)e=end;
                l=std::clamp(l-start+offs(2,45),int64_t(0),int64_t(sample.frames));
                e=std::clamp(e-start+offs(3,50),int64_t(0),int64_t(sample.frames));
                if(l>e)std::swap(l,e);
                if(e-l<2)z.loopMode=0; // native engine disables degenerate loops
                else {z.loopStart=int(l);z.loopEnd=int(e-1);}
            }
            z.root=get(ig,58,sample.root);if(z.root<0)z.root=sample.root;int correction=int(s.sh[h+41]);if(correction>=128)correction-=256;z.pitch=value(51)*100+value(52)+correction;z.keyTrack=value(56,100);z.level=sfzexport::clampRound(-4.0*value(48),sf2MinLevel,0);z.pan=int(std::round(value(17)/5.0));z.choke=get(ig,57,0);z.fixedKey=get(ig,46,-1);z.fixedVelocity=get(ig,47,-1);z.chorus=int(std::round(value(15)/10.0));z.reverb=int(std::round(value(16)/10.0));
            auto ms=[&](int op){int v=value(op,-12000);return v<=-12000?0:sfzexport::clampRound(1000*std::exp2(v/1200.0),0,100000);};auto freq=[&](int op){return sfzexport::clampRound(8176*std::exp2(value(op)/1200.0),1,110000);};
            z.ampDelay=ms(33);z.ampAttack=ms(34);z.ampHold=ms(35);z.ampDecay=ms(36);z.ampSustain=sfzexport::clampRound(100*std::pow(10.0,-value(37)/200.0),0,100);z.ampRelease=ms(38);z.ampHoldKey=value(39);z.ampDecayKey=value(40);
            z.cutoff=sfzexport::clampRound(8.176*std::exp2(value(8,13500)/1200.0),20,19912);z.resonance=value(9);z.modDelay=ms(25);z.modAttack=ms(26);z.modHold=ms(27);z.modDecay=ms(28);z.modSustain=int(std::round(100-value(29)/10.0));z.modRelease=ms(30);z.modHoldKey=value(31);z.modDecayKey=value(32);z.envPitch=value(7);z.envFilter=value(11);z.vibDelay=ms(23);z.vibFreq=freq(24);z.vibPitch=value(6);z.lfoDelay=ms(21);z.lfoFreq=freq(22);z.lfoPitch=value(5);z.lfoFilter=value(10);z.lfoVolume=value(13);
            z.mods=ig.mods;mergePresetImportMods(r,z.mods,pg.mods);require(z.mods.size()<=maxZoneMods,"Modulator count exceeds editor safety limit");
            const std::set<int> supported={0,1,2,3,4,5,6,7,8,9,10,11,12,13,15,16,17,21,22,23,24,25,26,27,28,29,30,31,32,33,34,35,36,37,38,39,40,41,43,44,45,46,47,48,50,51,52,53,54,56,57,58};for(const auto* g:{&ig,&pg})for(auto v:g->gen)if(!supported.count(v.first))r.warnings.insert("Unsupported SF2 generator "+std::to_string(v.first));
            fitImportedZone(r,z);
            // Preserve generator resolution lost by the display units (ms, percent, Hz).
            for(int op:{5,6,7,8,9,10,11,13,15,16,17,21,22,23,24,25,26,27,28,29,30,31,32,33,34,35,36,37,38,39,40,46,47,48,51,52,56}){auto member=nativeGeneratorMember(op);int def=op==8?13500:(op==21||op==23||op==25||op==26||op==27||op==28||op==30||op==33||op==34||op==35||op==36||op==38)?-12000:0;if(op==56)def=100;if(op==46||op==47)def=-1;int raw=(op==46||op==47)?get(ig,op,def):value(op,def);if(op==52)raw+=correction;if(op==46||op==47){if(raw<-1||raw>127){r.warnings.insert("Invalid fixed MIDI key or velocity limited");continue;}if(raw==-1)continue;}if(raw>=-32768&&raw<=32767)z.nativeGenerators.push_back({op,raw,z.*member});else r.warnings.insert("SF2 generator exceeds signed 16-bit range");}
            require(p.zones.size()<maxZones,"Too many editable SF2 zones");p.zones.push_back(std::move(z));
        }
    }p.validate(true);return r;
}
inline SourceImport importSF2Program(const Path& path,int bank,int program){sf2export::Source source(path);SF2ImportCache cache;return importSF2Program(source,bank,program,cache);}
struct LibraryImport {Project project;Library programs;std::set<std::string> warnings;};
inline LibraryImport finishLibraryImport(Library programs,std::set<std::string> warnings){
    require(!programs.empty(),"Source has no editable programs");auto project=programs.begin()->second;
    auto pool=packLibrary(project,programs);size_t i=1;
    for(auto& item:programs){const auto& refs=pool.refs.at(i++);for(size_t n=0;n<refs.size();++n)item.second.samples[n].bytes=pool.pool.samples[size_t(refs[n])].bytes;}
    project=programs.begin()->second;return {std::move(project),std::move(programs),std::move(warnings)};
}
template<class ReadSource>
inline LibraryImport importMappedPrograms(const std::vector<sf2export::Entry>& entries,ReadSource&& read,std::optional<Address> preferred={},const std::atomic<bool>* cancel=nullptr,std::atomic<int>* progress=nullptr) {
    Library programs;std::set<std::string> warnings;std::set<Address> addresses;
    for(size_t i=0;i<entries.size();++i){sf2export::checkCancel(cancel);const auto& e=entries[i];Address addr{e.bank,e.program};require(addr.first>=0&&addr.first<=128&&addr.second>=0&&addr.second<=127,"Mapped address outside editor range");require(addresses.insert(addr).second,"Duplicate mapped address");
        const auto prefix="Bank "+std::to_string(e.bank)+", Program "+std::to_string(e.program)+" ("+e.path.u8string()+"): ";
        try{auto item=read(e);for(const auto& w:item.warnings)warnings.insert(prefix+w);programs.emplace(addr,std::move(item.project));}
        catch(const sfzexport::NoSampleRegions& ex){warnings.insert(prefix+ex.what());}
        catch(const std::exception& ex){throw std::runtime_error(prefix+ex.what());}
        if(progress)progress->store(int(80*(i+1)/entries.size()));
    }
    sf2export::checkCancel(cancel);
    if(programs.empty()){std::string report="No playable programs remain";for(const auto& w:warnings)report+="\n"+w;throw sfzexport::NoSampleRegions(report);}
    auto result=finishLibraryImport(std::move(programs),std::move(warnings));
    if(preferred){auto it=result.programs.find(*preferred);if(it!=result.programs.end())result.project=it->second;}
    return result;
}
inline LibraryImport importSF2Library(const Path& path){
    sf2export::Source source(path);SF2ImportCache cache;Library programs;std::set<std::string> warnings;size_t zones=0;
    for(const auto& item:source.presets){const auto addr=item.first;require(addr.first>=0&&addr.first<=128&&addr.second>=0&&addr.second<=127,"SoundFont has a program outside the editor MIDI address range");
        try{auto imported=importSF2Program(source,addr.first,addr.second,cache);require(imported.project.zones.size()<=maxLibraryZones-zones,"Library zone limit exceeded");zones+=imported.project.zones.size();warnings.insert(imported.warnings.begin(),imported.warnings.end());programs.emplace(addr,std::move(imported.project));}
        catch(const std::exception& e){throw std::runtime_error("Bank "+std::to_string(addr.first)+", Program "+std::to_string(addr.second)+": "+e.what());}}
    return finishLibraryImport(std::move(programs),std::move(warnings));
}
// SFZ native regions: retain the original audio files as immutable project assets.
struct ImportedAudio {Sample sample;int loopStart=-1,loopEnd=-1;}; // inclusive
using LoadImportedAudio=std::function<ImportedAudio(const Path&)>;
inline SourceImport importSFZProgram(const Path& path,const LoadImportedAudio& load){
    using namespace sfzexport;Report report;Parser parser(path,report,nullptr);SourceImport r;r.warnings=report.warnings;auto& p=r.project;p.format=Format::sfz;p.name=path.stem().u8string();if(p.name.empty()||p.name.size()>256)p.name="Imported SFZ";std::map<Path,std::pair<int,ImportedAudio>> cache;std::map<Path,std::string> unavailable;size_t skipped=0;
    for(const auto& reg:parser.data()){auto o=reg.ops;std::set<std::string> used;auto text=[&](const char* k,std::string d={}){used.insert(k);return get(o,k,d);};auto n=[&](const char* k,double d){used.insert(k);return num(o,k,d);};auto noteVal=[&](const char* k,int d){used.insert(k);return note(o,k,d);};auto samplePath=text("sample");require(!samplePath.empty()&&samplePath[0]!='*',"SFZ uses a non-file sample; cannot import into editor");auto file=relativePath(reg.base,samplePath);if(auto bad=unavailable.find(file);bad!=unavailable.end()){++skipped;r.warnings.insert(sampleDiagnostic(reg,file,bad->second));continue;}auto it=cache.find(file);if(it==cache.end()){ImportedAudio a;try{a=load(file);}catch(const SampleUnavailable& e){unavailable.emplace(file,e.what());++skipped;r.warnings.insert(sampleDiagnostic(reg,file,e.what()));continue;}int id=p.addSample(a.sample);it=cache.emplace(file,std::make_pair(id,std::move(a))).first;}auto& a=it->second.second;Zone z;z.sample=it->second.first;z.root=a.sample.root;int k=noteVal("key",-1);z.low=noteVal("lokey",k<0?0:k);z.high=noteVal("hikey",k<0?127:k);z.root=noteVal("pitch_keycenter",k<0?z.root:k);z.lowVel=bounded(r,n("lovel",1),1,127);z.highVel=bounded(r,n("hivel",127),1,127);
        auto set=[&](int& v,const char* key,double scale=1){v=bounded(r,n(key,double(v)/scale)*scale,-((std::numeric_limits<int>::max)()-64),((std::numeric_limits<int>::max)()-64));};set(z.keyTrack,"pitch_keytrack");z.pitch=bounded(r,100*n("transpose",0)+n("tune",0),-4800,4800);double volume=n("volume",0),amp=n("amplitude",100);z.level=amp<=0?-14400:bounded(r,100*(volume+20*std::log10(amp/100)), -14399,4800);set(z.pan,"pan");set(z.startFrame,"offset");set(z.endFrame,"end");auto loop=text("loop_mode",a.loopStart>=0?"loop_continuous":"no_loop");z.loopMode=loop=="loop_continuous"?1:loop=="loop_sustain"?2:loop=="one_shot"?3:0;if(loop!="no_loop"&&!z.loopMode)r.warnings.insert("Unsupported SFZ loop mode "+loop);z.loopStart=std::max(0,a.loopStart);z.loopEnd=a.loopEnd;set(z.loopStart,"loop_start");set(z.loopEnd,"loop_end");
        z.ampRelease=0;set(z.ampDelay,"ampeg_delay",1000);set(z.ampAttack,"ampeg_attack",1000);set(z.ampHold,"ampeg_hold",1000);set(z.ampDecay,"ampeg_decay",1000);set(z.ampSustain,"ampeg_sustain");set(z.ampRelease,"ampeg_release",1000);set(z.cutoff,"cutoff");set(z.resonance,"resonance",10);
        auto enumVal=[&](const char* key,std::initializer_list<const char*> names,int def){auto s=text(key);if(s.empty())return def;int i=0;for(auto name:names){if(s==name)return i;++i;}r.warnings.insert(std::string("Unsupported SFZ ")+key+": "+s);return def;};z.filterType=enumVal("fil_type",{"lpf_2p","hpf_2p","bpf_2p","brf_2p","lpf_1p","hpf_1p"},0);z.trigger=enumVal("trigger",{"attack","release","first","legato"},0);z.offMode=enumVal("off_mode",{"fast","normal","time"},0);
        auto env=[&](const std::string& prefix){set(z.modDelay,(prefix+"delay").c_str(),1000);set(z.modAttack,(prefix+"attack").c_str(),1000);set(z.modHold,(prefix+"hold").c_str(),1000);set(z.modDecay,(prefix+"decay").c_str(),1000);set(z.modSustain,(prefix+"sustain").c_str());set(z.modRelease,(prefix+"release").c_str(),1000);};set(z.envPitch,"pitcheg_depth");set(z.envFilter,"fileg_depth");env("pitcheg_");if(z.envPitch&&z.envFilter)r.warnings.insert("Pitch and filter envelopes share editor timing");env("fileg_");set(z.vibDelay,"pitchlfo_delay",1000);set(z.vibFreq,"pitchlfo_freq",1000);set(z.vibPitch,"pitchlfo_depth");set(z.lfoDelay,"fillfo_delay",1000);set(z.lfoFreq,"fillfo_freq",1000);set(z.lfoFilter,"fillfo_depth");if(z.lfoFilter&&o.count("amplfo_freq"))r.warnings.insert("Filter and amplitude LFO share editor timing");set(z.lfoDelay,"amplfo_delay",1000);set(z.lfoFreq,"amplfo_freq",1000);set(z.lfoVolume,"amplfo_depth",10);set(z.lfoPitch,"lfo1_pitch");set(z.lfoFreq,"lfo1_freq",1000);set(z.lfoDelay,"lfo1_delay",1000);
        set(z.choke,"group");set(z.chokeTarget,"off_by");set(z.offTime,"off_time",1000);set(z.reverb,"effect1");set(z.chorus,"effect2");set(z.seqLength,"seq_length");set(z.seqPosition,"seq_position");set(z.randomLow,"lorand",1000);set(z.randomHigh,"hirand",1000);set(z.ampVelTrack,"amp_veltrack");set(z.filterVelTrack,"fil_veltrack");set(z.bendUp,"bend_up");set(z.bendDown,"bend_down");set(z.pitchRandom,"pitch_random");set(z.ampRandom,"amp_random",10);set(z.delayRandom,"delay_random",1000);set(z.offsetRandom,"offset_random");set(z.stereoWidth,"width");set(z.stereoPosition,"position");set(z.filterKeyTrack,"fil_keytrack");z.filterKeyCenter=noteVal("fil_keycenter",60);set(z.notePolyphony,"note_polyphony");z.sustainSwitch=text("sustain_sw","on")=="off"?0:1;
        for(const auto& kv:o){if(used.count(kv.first))continue;bool done=false;for(const auto& d:modDestinations){if(!d.sfzOpcode)continue;std::string prefix=d.sfzOpcode;if(kv.first.rfind(prefix,0)!=0)continue;auto suffix=kv.first.substr(prefix.size());if(suffix.empty()||suffix.find_first_not_of("0123456789")!=std::string::npos)continue;int cc=std::stoi(suffix);Modulation m{128+cc,d.id,bounded(r,number(kv.second)/d.sfzScale,-sfzAmountLimit(d.id),sfzAmountLimit(d.id)),0,0,true};if(validMod(m)&&z.mods.size()<maxZoneMods){mergeImportMods(z.mods,{m},false);done=true;}break;}if(!done)r.warnings.insert("Unsupported SFZ opcode "+kv.first);}
        fitImportedZone(r,z);require(p.zones.size()<maxZones,"Too many editable SFZ regions");p.zones.push_back(std::move(z));
    }if(skipped){r.warnings.insert(std::to_string(skipped)+" regions omitted due to unavailable samples in "+path.u8string());if(p.zones.empty()){std::string message="No playable sampled regions remain in "+path.u8string();for(const auto& w:r.warnings)message+="\n"+w;throw NoSampleRegions(message);}}p.validate(true);return r;
}
}
