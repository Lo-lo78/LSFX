#pragma once
// SFZ-to-standard-SF2 conversion for sampled instruments. All work is offline.
#include "SoundFontExport.h"
#include <cmath>
#include <cctype>
#include <regex>
#include <sstream>
#include <functional>
namespace lsfx::sfzexport {
using namespace sf2export;
using Ops=std::map<std::string,std::string>;
struct Audio {int rate=0,channels=0,root=60; int64_t loopStart=-1,loopEnd=-1; std::vector<float> pcm;U64 sourceBytes=0;int sourceBits=0;}; // interleaved, loop end exclusive
using Decode=std::function<Audio(const Path&)>;
// Recoverable external sample failures only; cancellation, RAM and structural errors remain fatal.
struct SampleUnavailable : std::runtime_error {using std::runtime_error::runtime_error;};
struct NoSampleRegions : std::runtime_error {using std::runtime_error::runtime_error;};
struct Report {std::set<std::string> warnings;size_t regions=0,skipped=0,sampleSkipped=0;U64 referencedFrames=0,selectedFrames=0,storedFrames=0,guardFrames=0,sourceBytes=0;int bits=24;std::set<int> inputDepths;void warn(const std::string& s){warnings.insert(s);}};
inline std::string utf8(const Path& p){return p.u8string();}
inline std::string lower(std::string s){for(auto& c:s)c=char(std::tolower(static_cast<unsigned char>(c)));return s;}
inline std::string trim(std::string s){auto a=s.find_first_not_of(" \t\r\n");if(a==std::string::npos)return {};return s.substr(a,s.find_last_not_of(" \t\r\n")-a+1);}
inline std::string unquote(std::string s){s=trim(s);if(s.size()>=2&&s.front()=='"'&&s.back()=='"')return s.substr(1,s.size()-2);return s;}
inline Path relativePath(const Path& base,std::string s){s=unquote(s);std::replace(s.begin(),s.end(),'\\','/');auto p=std::filesystem::u8path(s);return (p.is_absolute()?p:base/p).lexically_normal();}
inline std::string get(const Ops& o,const std::string& k,std::string def={}){auto i=o.find(k);return i==o.end()?def:i->second;}
inline double number(const std::string& s){size_t n=0;double v=std::stod(s,&n);require(n==s.size()&&std::isfinite(v),"Invalid numeric SFZ opcode");return v;}
inline double num(const Ops& o,const std::string& k,double d){auto i=o.find(k);return i==o.end()?d:number(i->second);}
inline int key(std::string s){s=lower(s);if(!s.empty()&&s[0]>='a'&&s[0]<='g'){const int notes[]={9,11,0,2,4,5,7};int n=notes[s[0]-'a'];size_t j=1;if(j<s.size()&&(s[j]=='#'||s[j]=='b'))n+=s[j++]=='#'?1:-1;return int(number(s.substr(j))+1)*12+n;}return int(number(s));}
inline int note(const Ops& o,const std::string& k,int d){auto i=o.find(k);return i==o.end()?d:key(i->second);}
inline int clampRound(double v,int lo,int hi){return int(std::round(std::clamp(v,double(lo),double(hi))));}
inline void merge(Ops& dst,const Ops& src){for(auto& x:src)dst[x.first]=x.second;}
struct NativeMod {int source,destination,amount,secondary,transform;};
struct Region {Ops ops;Path base;std::vector<NativeMod> nativeMods;int editorAttenuation=-1;std::map<int,int> exactGenerators;};
inline std::string sampleDiagnostic(const Region& reg,const Path& file,const std::string& reason){const auto& o=reg.ops;const auto k=get(o,"key");return reason+": "+file.u8string()+"; MIDI key "+get(o,"lokey",k.empty()?"0":k)+" to "+get(o,"hikey",k.empty()?"127":k)+"; velocity "+get(o,"lovel","0")+" to "+get(o,"hivel","127");}
class Parser {
    Path root;Ops control,global,master,group,current,defines;std::string header;std::vector<Region> regions;Report& report;const std::atomic<bool>* cancel;size_t total=0;
    std::string expand(std::string s){static const std::regex macro(R"(\$[A-Za-z_][A-Za-z0-9_]*)");for(int i=0;i<32;++i){std::smatch m;if(!std::regex_search(s,m,macro))return s;auto it=defines.find(m.str());require(it!=defines.end(),"Undefined SFZ macro");s.replace(size_t(m.position()),size_t(m.length()),it->second);}throw std::runtime_error("Recursive SFZ macro");}
    void finish(){if(header=="region"){Ops o=global;merge(o,master);merge(o,group);merge(o,current);auto base=relativePath(root,get(control,"default_path"));if(auto i=control.find("default_path");i==control.end())base=root;for(const auto& kv:control)if(kv.first.rfind("set_cc",0)==0)o[kv.first]=kv.second;regions.push_back({std::move(o),base});}current.clear();}
    void next(std::string h){finish();header=lower(h);if(header=="global"){global.clear();master.clear();group.clear();}else if(header=="master"){master.clear();group.clear();}else if(header=="group")group.clear();else if(header!="region"&&header!="control")report.warn("header <"+header+">");}
    void assign(std::string k,std::string v){k=lower(k);v=expand(unquote(v));if(k=="loopmode")k="loop_mode";if(k=="loopstart")k="loop_start";if(k=="loopend")k="loop_end";if(k=="amp_vel2attack")k="ampeg_vel2attack";
        if(header=="global")global[k]=v;else if(header=="master")master[k]=v;else if(header=="group")group[k]=v;else if(header=="region")current[k]=v;else if(header=="control"){control[k]=v;if(k!="default_path"&&k.rfind("label_cc",0)!=0&&k.rfind("set_cc",0)!=0)report.warn("control "+k);}else report.warn("opcode outside region: "+k);}
    void parseFile(const Path& p,int depth){checkCancel(cancel);require(depth<32,"SFZ include nesting too deep");std::ifstream f(p,std::ios::binary);require(bool(f),"Cannot open SFZ or included file");std::string line,body;bool block=false;while(std::getline(f,line)){checkCancel(cancel);total+=line.size()+1;require(total<=64*1024*1024,"SFZ text size limit exceeded");std::string clean;bool quote=false;for(size_t i=0;i<line.size();++i){char c=line[i];if(block){if(c=='*'&&i+1<line.size()&&line[i+1]=='/'){block=false;++i;}continue;}if(c=='"')quote=!quote;if(!quote&&c=='/'&&i+1<line.size()){if(line[i+1]=='/')break;if(line[i+1]=='*'){block=true;++i;continue;}}clean+=c;}if(clean.rfind("\xef\xbb\xbf",0)==0)clean.erase(0,3);auto t=trim(clean);if(t.rfind("#include",0)==0||t.rfind("#define",0)==0){tokens(body);body.clear();if(t.rfind("#include",0)==0){auto name=expand(unquote(trim(t.substr(8))));parseFile(relativePath(p.parent_path(),name),depth+1);}else{auto d=trim(t.substr(7));auto sep=d.find_first_of(" \t");require(sep!=std::string::npos&&d[0]=='$',"Invalid SFZ define");defines[d.substr(0,sep)]=unquote(trim(d.substr(sep)));}}else if(!t.empty()&&t[0]=='#'){tokens(body);body.clear();report.warn("unsupported preprocessor directive");}else{body+=clean;body+='\n';}}require(!block,"Unterminated SFZ comment");tokens(body);}
    void tokens(const std::string& s){ // values may include spaces, until next header/opcode assignment
        static const std::regex token(R"(<\s*([A-Za-z0-9_]+)\s*>|([A-Za-z_][A-Za-z0-9_]*)\s*=)");
        std::vector<std::smatch> matches;for(std::sregex_iterator i(s.begin(),s.end(),token),e;i!=e;++i)matches.push_back(*i);
        for(size_t j=0;j<matches.size();++j){checkCancel(cancel);auto& m=matches[j];if(m[1].matched)next(m[1]);else{size_t a=size_t(m.position()+m.length()),b=j+1<matches.size()?size_t(matches[j+1].position()):s.size();assign(m[2],s.substr(a,b-a));}}
    }
public: Parser(const Path& p,Report& r,const std::atomic<bool>* c):root(p.parent_path()),report(r),cancel(c){parseFile(p,0);finish();}const auto& data()const{return regions;}
};
inline Bytes chunk(const char* id,const Bytes& data){Bytes b;tag(b,id);add32(b,size32(data.size()));append(b,data);if(data.size()&1)b.push_back(0);return b;}
inline Bytes text(const std::string& s){Bytes b(s.begin(),s.end());b.push_back(0);if(b.size()&1)b.push_back(0);return b;}
inline void write(std::ostream& f,const Bytes& b){if(!b.empty())f.write(reinterpret_cast<const char*>(b.data()),std::streamsize(b.size()));require(bool(f),"Cannot write temporary SFZ SoundFont");}
inline void gen(Bytes& b,int op,int val){add16(b,uint16_t(op));add16(b,uint16_t(val));}
inline void mod(Bytes& b,int src,int dst,int amount,int amtSrc=0){add16(b,uint16_t(src));add16(b,uint16_t(dst));add16(b,uint16_t(amount));add16(b,uint16_t(amtSrc));add16(b,0);}
inline int tc(double seconds,int hi=8000){return seconds<=0?-12000:clampRound(1200*std::log2(seconds),-12000,hi);}
inline int attenuation(double gain){return gain<=0?1440:clampRound(-200*std::log10(gain),0,1440);}
struct ProgramSpan {int bank,program;std::string name;size_t first,count;};
// A library may contain thousands of regions. SF2 instrument generators are
// indexed by uint16_t; omitting exact defaults keeps the tables compact.
inline bool defaultInstrumentGenerator(int op,int v){
    switch(op){case 8:return v==13500;case 43:case 44:return v==0x7f00;case 56:return v==100;
    case 21:case 23:case 25:case 26:case 27:case 28:case 30:case 33:case 34:case 35:case 36:case 38:return v==-12000;
    case 5:case 6:case 7:case 9:case 10:case 11:case 13:case 15:case 16:case 17:case 22:case 24:case 29:case 31:case 32:case 37:case 39:case 40:case 48:case 51:case 52:case 54:case 57:return v==0;
    default:return false;}
}
struct LowByteSpool {
    Path dir;std::fstream file;
    explicit LowByteSpool(bool enabled){if(!enabled)return;auto base=std::filesystem::temp_directory_path();std::random_device random;for(int n=0;n<64;++n){auto candidate=base/("lsfx-sm24-"+std::to_string(random())+"-"+std::to_string(random()));if(std::filesystem::create_directory(candidate)){dir=candidate;break;}}require(!dir.empty(),"Cannot create private SF2 low-byte spool");try{file.open(dir/"low.bin",std::ios::binary|std::ios::in|std::ios::out|std::ios::trunc);require(bool(file),"Cannot open SF2 low-byte spool");}catch(...){std::error_code ec;std::filesystem::remove_all(dir,ec);throw;}}
    ~LowByteSpool(){file.close();if(!dir.empty()){std::error_code ec;std::filesystem::remove_all(dir,ec);}}
};
inline void convertRegionsToStream(const std::vector<Region>& regions,const std::string& name,std::ostream& f,const Decode& decode,Report& report,const std::atomic<bool>* cancel=nullptr,const std::vector<ProgramSpan>& spans={},bool compactExternal=false,bool highResolution=true){
    require(!regions.empty(),"SFZ contains no regions");
    Bytes ph,pb,pg,pm,ih,ib,ig,im,sh,info;tag(info,"INFO");Bytes ver;add16(ver,2);add16(ver,highResolution?4:1);append(info,chunk("ifil",ver));append(info,chunk("isng",text("EMU8000")));append(info,chunk("INAM",text(name)));append(info,chunk("ICMT",text("Converted from SFZ; source license applies.")));info=chunk("LIST",info);
    // Stream PCM to disk, then append tables and patch sizes. No complete source bank held in RAM.
    require(bool(f),"Cannot open conversion stream");Bytes head;tag(head,"RIFF");add32(head,0);tag(head,"sfbk");append(head,info);tag(head,"LIST");const auto listSize=head.size();add32(head,0);tag(head,"sdta");tag(head,"smpl");const auto pcmSize=head.size();add32(head,0);write(f,head);
    LowByteSpool low(highResolution);report.bits=highResolution?24:16;U64 sampleCount=0;using CacheKey=std::tuple<Path,int64_t,int64_t,int64_t,int64_t,int,int>;std::map<CacheKey,uint16_t> cache;using PcmKey=std::tuple<Path,int64_t,int64_t,int,int>;std::map<PcmKey,U64> pcmCache;U64 guardFrames=0;Path lastPath;Audio audio;std::set<Path> measuredSources;std::map<Path,std::string> unavailable;
    const std::set<std::string> known={"sample","key","lokey","hikey","lovel","hivel","pitch_keycenter","pitch_keytrack","transpose","tune","volume","amplitude","pan","offset","end","loop_start","loop_end","loop_mode","ampeg_delay","ampeg_attack","ampeg_hold","ampeg_decay","ampeg_sustain","ampeg_release","amp_veltrack","cutoff","resonance","fil_type","fileg_depth","fileg_delay","fileg_attack","fileg_hold","fileg_decay","fileg_sustain","fileg_release","pitcheg_depth","pitcheg_delay","pitcheg_attack","pitcheg_hold","pitcheg_decay","pitcheg_sustain","pitcheg_release","pitchlfo_freq","pitchlfo_depth","pitchlfo_delay","amplfo_freq","amplfo_depth","amplfo_delay","fillfo_freq","fillfo_depth","fillfo_delay","group","off_by","off_mode","trigger","seq_length","seq_position","lorand","hirand","sw_lokey","sw_hikey","sw_last","sw_default","sw_label","label","effect1","effect2","bend_up","bend_down","fil_veltrack","fil_keytrack","fil_keycenter","amp_keytrack","amp_keycenter","pitch_veltrack","lsfx_mod_lfo_pitch","lsfx_mod_lfo_freq","lsfx_mod_lfo_delay","lsfx_amp_hold_key","lsfx_amp_decay_key","lsfx_mod_hold_key","lsfx_mod_decay_key"};
    static const std::regex gate(R"((lo|hi)cc([0-9]+))");
    static const std::regex ccMod(R"((volume|gain|pan|cutoff|pitch|tune|resonance|amplitude)_(oncc|cc)([0-9]+))");
    std::vector<ProgramSpan> groups=spans.empty()?std::vector<ProgramSpan>{{0,0,name,0,regions.size()}}:spans;
    size_t expected=0;std::set<std::pair<int,int>> addresses;for(const auto& g:groups){require(g.first==expected&&g.count>0&&g.count<=regions.size()-expected&&g.bank>=0&&g.bank<=128&&g.program>=0&&g.program<=127&&addresses.emplace(g.bank,g.program).second,"Invalid program span");expected+=g.count;}require(expected==regions.size(),"Incomplete program spans");
    // Compact the current instrument before starting the next one, so large
    // mixed libraries never accumulate redundant records across instruments.
    // Identical complete modulator lists move to the global zone unchanged.
    auto compactGroup=[&](size_t first){
        const size_t count=ib.size()/4;if(count-first<16)return;
        if(!compactExternal&&spans.empty())return;
        const std::set<int> shareable={5,6,7,8,9,10,11,13,15,16,17,21,22,23,24,25,26,27,28,29,30,31,32,33,34,35,36,37,38,39,40,48,51,52,54,56,57};
        auto endGen=[&](size_t z){return z+1<count?size_t(u16(ib,(z+1)*4)):ig.size()/4;};
        auto endMod=[&](size_t z){return z+1<count?size_t(u16(ib,(z+1)*4+2)):im.size()/10;};
        const size_t g0=u16(ib,first*4),m0=u16(ib,first*4+2);
        std::map<int,uint16_t> common;Bytes commonMods=slice(im,m0*10,(endMod(first)-m0)*10);
        for(size_t z=first;z<count;++z){std::map<int,uint16_t> present;for(size_t g=u16(ib,z*4);g<endGen(z);++g){int op=u16(ig,g*4);if(shareable.count(op))present.emplace(op,u16(ig,g*4+2));}
            if(z==first)common=std::move(present);else for(auto it=common.begin();it!=common.end();){auto found=present.find(it->first);if(found==present.end()||found->second!=it->second)it=common.erase(it);else ++it;}
            if(!commonMods.empty()){size_t a=u16(ib,z*4+2);if(slice(im,a*10,(endMod(z)-a)*10)!=commonMods)commonMods.clear();}
        }
        if((common.empty()&&commonMods.empty())||count>=65535)return;
        Bytes newBags=slice(ib,0,first*4),newGens=slice(ig,0,g0*4),newMods=slice(im,0,m0*10);
        add16(newBags,index16(g0));add16(newBags,index16(m0));for(auto& x:common)gen(newGens,x.first,x.second);append(newMods,commonMods);
        for(size_t z=first;z<count;++z){add16(newBags,index16(newGens.size()/4));add16(newBags,index16(newMods.size()/10));for(size_t g=u16(ib,z*4);g<endGen(z);++g)if(!common.count(u16(ig,g*4)))append(newGens,slice(ig,g*4,4));if(commonMods.empty()){size_t a=u16(ib,z*4+2);append(newMods,slice(im,a*10,(endMod(z)-a)*10));}}
        ib=std::move(newBags);ig=std::move(newGens);im=std::move(newMods);
    };
    std::set<std::string> usedPresetNames;size_t group=0,regionIndex=0,groupStart=0;for(auto& reg:regions) {checkCancel(cancel);
        if(regionIndex==groups[group].first){if(group>0){require(ib.size()/4>groupStart,"Program has no convertible regions");compactGroup(groupStart);}groupStart=ib.size()/4;const auto& g=groups[group];auto p=record(38,uniquePresetName(compactPresetName(g.name),g.bank,g.program,usedPresetNames).c_str());put16(p,20,uint16_t(g.program));put16(p,22,uint16_t(g.bank));put16(p,24,index16(pb.size()/4));append(ph,p);add16(pb,index16(pg.size()/4));add16(pb,0);gen(pg,41,index16(ih.size()/22));auto inst=record(22,g.name.c_str());put16(inst,20,index16(groupStart));append(ih,inst);}
        ++regionIndex;if(group+1<groups.size()&&regionIndex==groups[group+1].first)++group;auto& o=reg.ops;bool gatedOut=false;
        for(auto& kv:o) {std::smatch m;if(std::regex_match(kv.first,m,gate)){auto cc=m[2].str();int n=int(number(cc));double initial=num(o,"set_cc"+cc,n==7?100:n==10?64:n==11?127:0);if((m[1]=="lo"&&initial<number(kv.second))||(m[1]=="hi"&&initial>number(kv.second)))gatedOut=true;report.warn("CC region conditions: initial controller values only");}else if(!known.count(kv.first)&&!std::regex_match(kv.first,ccMod)&&kv.first.rfind("set_cc",0)!=0)report.warn(kv.first);}
        if(gatedOut){++report.skipped;continue;}
        if(num(o,"end",0)==-1||get(o,"sample")=="*silence"){++report.skipped;report.warn("silent region omitted");continue;}
        auto trigger=lower(get(o,"trigger","attack"));if(trigger!="attack"&&trigger!="first"&&trigger!="legato"){++report.skipped;report.warn("trigger="+trigger+" (region omitted)");continue;}if(trigger!="attack")report.warn("trigger="+trigger+" approximated as attack");
        if(num(o,"seq_length",1)>1||o.count("seq_position")){report.warn("round robin: first position only");if(num(o,"seq_position",1)!=1){++report.skipped;continue;}}
        if(o.count("lorand")||o.count("hirand")){report.warn("random selection: midpoint 0.5 only");if(num(o,"lorand",0)>.5||num(o,"hirand",1)<=.5){++report.skipped;continue;}}
        if(o.count("sw_last")){report.warn("keyswitch: default articulation only if specified");if(o.count("sw_default")&&key(o.at("sw_last"))!=key(o.at("sw_default"))){++report.skipped;continue;}if(!o.count("sw_default"))throw std::runtime_error("SFZ keyswitch has no default articulation; cannot choose safely");}
        auto sampleName=get(o,"sample");require(!sampleName.empty()&&sampleName[0]!='*',"SFZ uses a missing sample or an internal oscillator; cannot convert to SF2 without rendering");auto samplePath=relativePath(reg.base,sampleName);if(auto bad=unavailable.find(samplePath);bad!=unavailable.end()){++report.skipped;++report.sampleSkipped;report.warn(sampleDiagnostic(reg,samplePath,bad->second));continue;}if(lastPath!=samplePath){try{audio=decode(samplePath);lastPath=samplePath;if(measuredSources.insert(samplePath).second){report.sourceBytes+=audio.sourceBytes;if(audio.sourceBits>0)report.inputDepths.insert(audio.sourceBits);}}catch(const SampleUnavailable& e){checkCancel(cancel);unavailable.emplace(samplePath,e.what());++report.skipped;++report.sampleSkipped;report.warn(sampleDiagnostic(reg,samplePath,e.what()));continue;}}require(audio.channels==1||audio.channels==2,"SFZ sample has more than two channels");require(audio.rate>=400&&audio.rate<=384000&&audio.pcm.size()%size_t(audio.channels)==0,"Invalid SFZ sample format");int64_t frames=int64_t(audio.pcm.size()/size_t(audio.channels));require(frames>0,"Empty SFZ audio sample");
        int64_t start=int64_t(std::clamp(num(o,"offset",0),0.0,double(frames))),end=int64_t(std::clamp(num(o,"end",double(frames-1))+1,0.0,double(frames)));require(start<end,"Invalid SFZ region sample bounds");
        auto mode=lower(get(o,"loop_mode",audio.loopStart>=0?"loop_continuous":"no_loop"));int loopMode=mode=="loop_continuous"?1:mode=="loop_sustain"?3:0;if(mode=="one_shot")report.warn("one_shot approximated by long release");else if(mode!="no_loop"&&!loopMode)report.warn("loop_mode="+mode+" approximated as no_loop");
        int64_t ls=int64_t(std::clamp(num(o,"loop_start",audio.loopStart>=0?double(audio.loopStart):double(start)),0.0,double(frames))),le=int64_t(std::clamp(num(o,"loop_end",audio.loopEnd>=0?double(audio.loopEnd-1):double(end-1))+1,0.0,double(frames)));if(!loopMode){ls=start;le=end;}
        const auto playStart=start,playEnd=end;
        if(reg.editorAttenuation>=0&&loopMode){ // native SF2 loop can extend outside playback offsets
            if(le-ls<2){loopMode=0;ls=start;le=end;}
            else {start=std::min(start,ls);end=std::max(end,le);}
        }
        require(ls>=start&&le<=end&&le>ls,"Invalid SFZ loop boundaries");
        int lo=note(o,"lokey",0),hi=note(o,"hikey",127),root=60;if(o.count("key"))lo=hi=root=key(o.at("key"));if(o.count("pitch_keycenter")){auto v=lower(o.at("pitch_keycenter"));root=v=="sample"?audio.root:key(v);}lo=std::clamp(lo,0,127);hi=std::clamp(hi,0,127);root=std::clamp(root,0,127);int lv=clampRound(num(o,"lovel",0),0,127),hv=clampRound(num(o,"hivel",127),0,127);require(lo<=hi&&lv<=hv,"Invalid SFZ key or velocity range");
        double volume=num(o,"volume",0),amplitude=num(o,"amplitude",100)/100.0,gain=std::pow(10.0,std::clamp(volume,-144.0,48.0)/20)*std::max(0.0,amplitude);int boost=clampRound(std::max(0.0,20*std::log10(std::max(gain,1e-12)))*100,0,4800);double baked=std::pow(10.0,boost/2000.0);int att=attenuation(gain/baked);if(reg.editorAttenuation>=0){boost=0;baked=1;att=reg.editorAttenuation;}if(boost)report.warn("positive source gain baked into PCM (clipping checked)");
        report.referencedFrames+=U64(frames)*audio.channels;report.selectedFrames+=U64(end-start)*audio.channels;auto cacheKey=CacheKey{samplePath,start,end,ls,le,root,boost};uint16_t first;auto found=cache.find(cacheKey);if(found!=cache.end())first=found->second;else{first=index16(sh.size()/46);cache.emplace(cacheKey,first);for(int ch=0;ch<audio.channels;++ch){auto r=record(46,(name.substr(0,16)+(audio.channels==2?(ch==0?" L":" R"):"")).c_str());auto key=PcmKey{samplePath,start,end,boost,ch};auto existing=pcmCache.find(key);const bool fresh=existing==pcmCache.end();U64 dest=fresh?sampleCount:existing->second;put32(r,20,size32(dest));put32(r,24,size32(dest+end-start));put32(r,28,size32(dest+ls-start));put32(r,32,size32(dest+le-start));put32(r,36,uint32_t(audio.rate));r[40]=uint8_t(root);put16(r,42,audio.channels==2?index16(size_t(first)+1-ch):0);put16(r,44,audio.channels==2?(ch==0?4:2):1);append(sh,r);if(!fresh)continue;require(sampleCount+U64(end-start)+46<=0x7fffffffULL,"SFZ sample data exceeds RIFF limit");pcmCache.emplace(key,dest);guardFrames+=46;Bytes block,lowBlock;block.reserve(65536);lowBlock.reserve(32768);for(int64_t i=start;i<end;++i){if((i&32767)==0)checkCancel(cancel);double v=audio.pcm[size_t(i)*audio.channels+ch]*baked;require(std::isfinite(v),"Invalid non-finite SFZ audio sample");if(v>1.0||v< -1.0)report.warn("PCM peak clipped");if(highResolution){auto q=uint32_t(pcm24(v));add16(block,uint16_t(q>>8));lowBlock.push_back(uint8_t(q));}else add16(block,uint16_t(clampRound(v*32768,-32768,32767)));if(block.size()>=65536){write(f,block);block.clear();if(highResolution){write(low.file,lowBlock);lowBlock.clear();}}}write(f,block);write(f,Bytes(92));if(highResolution){write(low.file,lowBlock);write(low.file,Bytes(46));}sampleCount+=U64(end-start)+46;require(sampleCount*(highResolution?3:2)<0xffffffffULL,"SFZ audio exceeds RIFF size limit");}}
        for(int ch=0;ch<audio.channels;++ch){std::set<int> emitted;auto emit=[&](int op,int v){emitted.insert(op);auto it=reg.exactGenerators.find(op);if(it!=reg.exactGenerators.end()&&((op!=17&&op!=48)||audio.channels==1))v=it->second;if((!compactExternal&&spans.size()<=1)||!defaultInstrumentGenerator(op,v))gen(ig,op,v);};add16(ib,index16(ig.size()/4));add16(ib,index16(im.size()/10));emit(43,lo|(hi<<8));emit(44,lv|(hv<<8));
            if(playStart!=start){const auto d=playStart-start;emit(0,int(d%32768));emit(4,int(d/32768));}
            if(playEnd!=end){const auto d=playEnd-end;emit(1,int(d%32768));emit(12,int(d/32768));}
            // Standard SF2 generators; times and sustain shapes are approximations.
            double cents=num(o,"transpose",0)*100+num(o,"tune",0);int coarse=clampRound(std::trunc(cents/100),-120,120);emit(51,coarse);emit(52,clampRound(cents-coarse*100,-99,99));double track=num(o,"pitch_keytrack",100);emit(56,clampRound(track,0,1200));if(track<0||track>1200)report.warn("pitch_keytrack outside SF2 range");
            double pan=std::clamp(num(o,"pan",0),-100.0,100.0);int localAtt=att;if(audio.channels==2){emit(17,ch==0?-500:500);int stereoAtt=attenuation(1-std::max(0.0,(ch==0?pan:-pan)/100));localAtt=std::min(1440,att+(reg.editorAttenuation>=0?clampRound(stereoAtt/0.4,0,1440):stereoAtt));}else emit(17,clampRound(pan*5,-500,500));emit(48,localAtt);
            emit(33,tc(num(o,"ampeg_delay",0),5000));emit(34,tc(num(o,"ampeg_attack",0)));emit(35,tc(num(o,"ampeg_hold",0),5000));emit(36,tc(num(o,"ampeg_decay",0)));emit(37,std::min(1440,attenuation(num(o,"ampeg_sustain",100)/100)));emit(38,tc(mode=="one_shot"?100:num(o,"ampeg_release",0.001),8000));
            if(o.count("cutoff")){emit(8,clampRound(1200*std::log2(std::max(1.0,num(o,"cutoff",20000))/8.176),1500,13500));if(o.count("fil_type")&&get(o,"fil_type")!="lpf_2p")report.warn("filter type approximated as SF2 low-pass");}emit(9,clampRound(num(o,"resonance",0)*10,0,960));
            if(o.count("fileg_depth")||o.count("pitcheg_depth")){bool filter=o.count("fileg_depth");std::string pre=filter?"fileg_":"pitcheg_";emit(11,clampRound(num(o,"fileg_depth",0),-12000,12000));emit(7,clampRound(num(o,"pitcheg_depth",0),-12000,12000));if(filter&&o.count("pitcheg_depth"))report.warn("pitch and filter share one SF2 modulation envelope");for(int k=0;k<6;++k){const char* names[]={"delay","attack","hold","decay","sustain","release"};emit(25+k,k==4?clampRound(1000-10*num(o,pre+names[k],100),0,1000):tc(num(o,pre+names[k],0),k==0||k==2?5000:8000));}}
            if(o.count("pitchlfo_freq")||o.count("pitchlfo_depth")){emit(24,clampRound(1200*std::log2(std::max(.001,num(o,"pitchlfo_freq",1))/8.176),-16000,4500));emit(23,tc(num(o,"pitchlfo_delay",0),5000));emit(6,clampRound(num(o,"pitchlfo_depth",0),-12000,12000));}
            if(o.count("amplfo_depth")||o.count("fillfo_depth")||o.count("amplfo_freq")||o.count("fillfo_freq")){bool filter=o.count("fillfo_depth")||o.count("fillfo_freq");std::string pre=filter?"fillfo_":"amplfo_";emit(22,clampRound(1200*std::log2(std::max(.001,num(o,pre+"freq",1))/8.176),-16000,4500));emit(21,tc(num(o,pre+"delay",0),5000));emit(10,clampRound(num(o,"fillfo_depth",0),-12000,12000));emit(13,clampRound(num(o,"amplfo_depth",0)*10,-960,960));if(filter&&o.count("amplfo_depth"))report.warn("amplitude and filter share one SF2 modulation LFO");}
            if(o.count("lsfx_mod_lfo_pitch")){emit(5,clampRound(num(o,"lsfx_mod_lfo_pitch",0),-12000,12000));if(!o.count("amplfo_depth")&&!o.count("fillfo_depth")&&!o.count("amplfo_freq")&&!o.count("fillfo_freq")){emit(22,clampRound(1200*std::log2(std::max(.001,num(o,"lsfx_mod_lfo_freq",5))/8.176),-16000,4500));emit(21,tc(num(o,"lsfx_mod_lfo_delay",0),5000));}}
            if(o.count("lsfx_amp_hold_key"))emit(39,clampRound(num(o,"lsfx_amp_hold_key",0),-1200,1200));
            if(o.count("lsfx_amp_decay_key"))emit(40,clampRound(num(o,"lsfx_amp_decay_key",0),-1200,1200));
            if(o.count("lsfx_mod_hold_key"))emit(31,clampRound(num(o,"lsfx_mod_hold_key",0),-1200,1200));
            if(o.count("lsfx_mod_decay_key"))emit(32,clampRound(num(o,"lsfx_mod_decay_key",0),-1200,1200));
            if(o.count("effect1"))emit(16,clampRound(num(o,"effect1",0)*10,0,1000));
            if(o.count("effect2"))emit(15,clampRound(num(o,"effect2",0)*10,0,1000));
            double vel=std::clamp(num(o,"amp_veltrack",100),-100.0,100.0);
            if(reg.editorAttenuation<0&&vel!=100){mod(im,0x0502,48,0);if(vel!=0){
                // Fit linear and concave SF2 attenuation modulators to the mixed squared-velocity gain in centibels. Negative tracking reverses the curve.
                const bool reverse=vel<0;std::array<std::array<double,3>,127> basis{};std::array<double,127> target{};
                for(int v=1;v<=127;++v){double x=double(v)/127.0,curve=reverse?1-x*x:x*x;double gain=1-std::abs(vel)/100*(1-curve);target[v-1]=std::min(960.0,-200*std::log10(std::max(gain,1e-8)));double t=reverse?x:1-x;basis[v-1]={t,std::min(1.0,-400.0/960.0*std::log10(std::max(1-t,1e-8))),std::max(0.0,1+400.0/960.0*std::log10(std::max(t,1e-8)))};}
                // Non-negative least squares over at most two standard monotone curves.
                // This avoids a velocity curve which gets louder at very low velocities.
                std::array<int,3> best{};double bestError=std::numeric_limits<double>::infinity();
                auto consider=[&](std::array<int,3> w){double err=0;for(size_t i=0;i<target.size();++i){double value=0;for(int k=0;k<3;++k)value+=w[k]*basis[i][k];double delta=value-target[i];err+=delta*delta;}if(err<bestError){bestError=err;best=w;}};
                for(int i=0;i<3;++i){double aa=0,ay=0;for(size_t v=0;v<target.size();++v){aa+=basis[v][i]*basis[v][i];ay+=basis[v][i]*target[v];}std::array<int,3> w{};w[i]=clampRound(ay/aa,0,960);consider(w);for(int j=i+1;j<3;++j){double ab=0,bb=0,by=0;for(size_t v=0;v<target.size();++v){ab+=basis[v][i]*basis[v][j];bb+=basis[v][j]*basis[v][j];by+=basis[v][j]*target[v];}double det=aa*bb-ab*ab;if(det<=0)continue;double a=(ay*bb-by*ab)/det,b=(by*aa-ay*ab)/det;if(a<0||b<0)continue;w={};w[i]=clampRound(a,0,960);w[j]=clampRound(b,0,960);consider(w);}}
                if(reverse){if(best[1])mod(im,0x0402,48,best[1]);}else put16(im,im.size()-6,uint16_t(best[1]));
                if(best[0])mod(im,reverse?0x0002:0x0102,48,best[0]);if(best[2])mod(im,reverse?0x0802:0x0902,48,best[2]);report.warn("amp_veltrack curve fitted to SF2 attenuation (approximate)");}}
            if(reg.editorAttenuation<0&&(o.count("bend_up")||o.count("bend_down"))){int up=clampRound(num(o,"bend_up",200),-12000,12000),down=clampRound(num(o,"bend_down",-200),-12000,12000);mod(im,0x020e,52,0,16);if(up==-down){if(up)mod(im,0x020e,52,up);}else{if(up)mod(im,0x020e,52,up,0x0c0e);if(down)mod(im,0x020e,52,-down,0x0d0e);report.warn("asymmetric pitch bend uses switched SF2 modulators; player compatibility may vary");}}
            if(o.count("pitch_veltrack"))mod(im,0x0002,52,clampRound(num(o,"pitch_veltrack",0),-12000,12000));
            if(o.count("fil_veltrack"))mod(im,0x0002,8,clampRound(num(o,"fil_veltrack",0),-12000,12000));
            if(o.count("fil_keytrack")){int track=clampRound(num(o,"fil_keytrack",0),-1200,1200);mod(im,0x0003,8,clampRound(track*127.0,-32768,32767));report.warn("fil_keytrack approximated (key center not preserved)");}
            for(const auto& kv:o){std::smatch m;if(!std::regex_match(kv.first,m,ccMod))continue;int cc=int(number(m[3]));if(cc<0||cc>127){report.warn(kv.first);continue;}auto target=m[1].str();double value=number(kv.second);int dst=48,amount=0;if(target=="volume"||target=="gain")amount=clampRound(-10*value,-1440,1440);else if(target=="pan"){dst=17;amount=clampRound(value*5,-500,500);}else if(target=="cutoff"){dst=8;amount=clampRound(value,-12000,12000);}else if(target=="pitch"||target=="tune"){dst=52;amount=clampRound(value,-12000,12000);}else if(target=="resonance"){dst=9;amount=clampRound(value*10,-960,960);}else{report.warn(kv.first);continue;}mod(im,0x80|cc,dst,amount);report.warn("CC modulations approximated with standard SF2 modulators");}
            for(auto k:{"amp_keytrack","amp_keycenter","fil_keycenter","off_mode","sw_lokey","sw_hikey","sw_default"})if(o.count(k))report.warn(k);
            if(o.count("group")||o.count("off_by")){double g=num(o,"group",0),off=num(o,"off_by",0);if(g>0&&g<=127&&g==off&&std::floor(g)==g)emit(57,int(g));else if(g!=0||off!=0)report.warn("asymmetric or out-of-range group/off_by cannot be represented exactly");}
            for(const auto& m:reg.nativeMods){mod(im,m.source,m.destination,m.amount,m.secondary);put16(im,im.size()-2,uint16_t(m.transform));}
            for(const auto& exact:reg.exactGenerators)if(!emitted.count(exact.first))emit(exact.first,exact.second);emit(54,loopMode);emit(53,index16(size_t(first)+ch));index16(ig.size()/4);index16(im.size()/10);index16(ib.size()/4);
        }++report.regions;
    }
    if(report.regions==0&&report.sampleSkipped>0&&spans.empty())throw NoSampleRegions("No playable sampled regions remain");
    compactGroup(groupStart);
    require(report.regions>0&&!sh.empty()&&ib.size()/4>groupStart,"Program has no convertible sampled regions");auto p=record(38,"EOP");put16(p,24,index16(pb.size()/4));append(ph,p);add16(pb,index16(pg.size()/4));add16(pb,0);gen(pg,0,0);pm.resize(10);auto term=record(22,"EOI");put16(term,20,index16(ib.size()/4));append(ih,term);add16(ib,index16(ig.size()/4));add16(ib,index16(im.size()/10));gen(ig,0,0);im.resize(im.size()+10);append(sh,record(46,"EOS"));
    Bytes pd;tag(pd,"pdta");append(pd,chunk("phdr",ph));append(pd,chunk("pbag",pb));append(pd,chunk("pmod",pm));append(pd,chunk("pgen",pg));append(pd,chunk("inst",ih));append(pd,chunk("ibag",ib));append(pd,chunk("imod",im));append(pd,chunk("igen",ig));append(pd,chunk("shdr",sh));pd=chunk("LIST",pd);U64 lowChunk=0;if(highResolution){lowChunk=8+sampleCount+(sampleCount&1);Bytes h;tag(h,"sm24");add32(h,size32(sampleCount+(sampleCount&1)));write(f,h);low.file.flush();require(bool(low.file),"Cannot flush SF2 low-byte spool");low.file.seekg(0);Bytes block(65536);for(U64 off=0;off<sampleCount;){checkCancel(cancel);auto n=size_t(std::min<U64>(block.size(),sampleCount-off));low.file.read(reinterpret_cast<char*>(block.data()),std::streamsize(n));require(bool(low.file),"Cannot read SF2 low-byte spool");f.write(reinterpret_cast<const char*>(block.data()),std::streamsize(n));require(bool(f),"Cannot write sm24");off+=n;}if(sampleCount&1)write(f,Bytes(1));}report.storedFrames=sampleCount;report.guardFrames=guardFrames;write(f,pd);auto patch=[&](size_t pos,U64 value){Bytes b;add32(b,size32(value));f.seekp(std::streamoff(pos));write(f,b);};patch(4,head.size()+sampleCount*2+lowChunk+pd.size()-8);patch(listSize,12+sampleCount*2+lowChunk);patch(pcmSize,sampleCount*2);f.flush();require(bool(f),"Cannot finalize temporary SFZ SoundFont");
}
inline void convertRegions(const std::vector<Region>& regions,const std::string& name,const Path& out,const Decode& decode,Report& report,const std::atomic<bool>* cancel=nullptr,bool compactExternal=false,bool highResolution=true){
    std::fstream f(out,std::ios::binary|std::ios::out|std::ios::trunc);require(bool(f),"Cannot open temporary conversion file");convertRegionsToStream(regions,name,f,decode,report,cancel,{},compactExternal,highResolution);
}
inline void convert(const Path& path,const Path& out,const Decode& decode,Report& report,const std::atomic<bool>* cancel=nullptr,bool highResolution=true){
    Parser parsed(path,report,cancel);convertRegions(parsed.data(),utf8(path.stem()),out,decode,report,cancel,true,highResolution);
}
}
