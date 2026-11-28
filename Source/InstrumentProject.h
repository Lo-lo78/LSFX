#pragma once
// Editor-only model. Original audio bytes are immutable and shared by zones,
// snapshots and offline jobs. Nothing here is called from processBlock.
#include "SfzSoundFontExport.h"
#include <memory>
#include <array>
#include <optional>
#include <tuple>
#include <iomanip>
#include <limits>
#include <cstring>
namespace lsfx::instrument {
using namespace sf2export;
constexpr size_t maxZoneMods=1024, maxNativeGenerators=48;
constexpr size_t maxSamples=size_t((std::numeric_limits<int>::max)())-1, maxZones=size_t((std::numeric_limits<int>::max)())-1, maxLibraryZones=(std::numeric_limits<size_t>::max)(), maxSampleBytes=size_t((std::numeric_limits<int>::max)()), maxHistoryBytes=1024ull*1024*1024;
using Blob=std::vector<uint8_t>;
struct Sample {
    std::string name,extension;
    std::shared_ptr<const Blob> bytes;
    uint64_t hash=0;
    int root=60;
    int frames=0; // derived from immutable audio, not separately stored
};
// Source uses standard SF2 source bits; SFZ uses CC-only, positive linear.
struct Modulation {
    int source=129,destination=8,amount=0,secondary=0,transform=0;
    bool sfz=false;
    bool operator==(const Modulation& m) const {return std::tie(source,destination,amount,secondary,transform,sfz)==std::tie(m.source,m.destination,m.amount,m.secondary,m.transform,m.sfz);}
};
// Explicit copies of the ten standard defaults as implemented by FluidSynth 2.4.4.
// They can be materialized on demand rather than bloating every zone in a bank.
inline const std::array<Modulation,10> sf2DefaultMods{{
 {0x502,48,960,0,0,false},{0x102,8,-2400,0xc02,0,false},{13,6,50,0,0,false},
 {0x81,6,50,0,0,false},{0x587,48,960,0,0,false},{0x28a,17,500,0,0,false},
 {0x58b,48,960,0,0,false},{0xdb,16,200,0,0,false},{0xdd,15,200,0,0,false},
 {0x20e,52,12700,16,0,false}}};
inline bool validCC(int cc){return cc>=1&&cc<=119&&cc!=6&&cc!=32&&cc!=38&&!(cc>=96&&cc<=101);}
inline bool validSF2CC(int cc){return cc==96||cc==97||validCC(cc);}
inline bool validSource(int s,bool secondary=false){if(s<0||s>4095||(s>>10)>3)return false;int n=s&127;if(s&128)return validSF2CC(n);return (n==0&&secondary)||n==2||n==3||n==10||n==13||n==14||n==16;}
struct ModDestination {int id;const char* key;const char* name;const char* unit;const char* sfzOpcode;double sfzScale;};
inline constexpr ModDestination modDestinations[]={
 {48,"level","Level (attenuation)","centibels","volume_oncc",.1},
 {17,"pan","Pan","0.1 percent of full span","pan_oncc",.1},
 {52,"pitch","Pitch (fine tune)","cents","pitch_oncc",1},
 {51,"pitch","Coarse Tune","semitones",nullptr,0},
 {0,"startFrame","Sample Start Offset","frames",nullptr,0},{4,"startFrame","Sample Start Coarse Offset","32768 frames",nullptr,0},
 {1,"endFrame","Sample End Offset","frames",nullptr,0},{12,"endFrame","Sample End Coarse Offset","32768 frames",nullptr,0},
 {2,"loopStart","Loop Start Offset","frames",nullptr,0},{45,"loopStart","Loop Start Coarse Offset","32768 frames",nullptr,0},
 {3,"loopEnd","Loop End Offset","frames",nullptr,0},{50,"loopEnd","Loop End Coarse Offset","32768 frames",nullptr,0},
 {56,"keyTrack","Key Tracking","cents/key",nullptr,0},
 {46,"fixedKey","Fixed MIDI Key","MIDI notes",nullptr,0},{47,"fixedVelocity","Fixed Velocity","velocity units",nullptr,0},
 {54,"loopMode","Sample Mode","units",nullptr,0},{57,"choke","Exclusive Class","units",nullptr,0},{58,"root","Root Key","MIDI notes",nullptr,0},
 {8,"cutoff","Filter Cutoff","cents","cutoff_oncc",1},
 {9,"resonance","Filter Resonance","0.1 dB","resonance_oncc",.1},
 {33,"ampDelay","Amp Delay","timecents",nullptr,0},{34,"ampAttack","Amp Attack","timecents",nullptr,0},{35,"ampHold","Amp Hold","timecents",nullptr,0},{36,"ampDecay","Amp Decay","timecents",nullptr,0},{37,"ampSustain","Amp Sustain (attenuation)","centibels",nullptr,0},{38,"ampRelease","Amp Release","timecents",nullptr,0},
 {25,"modDelay","Mod Delay","timecents",nullptr,0},{26,"modAttack","Mod Attack","timecents",nullptr,0},{27,"modHold","Mod Hold","timecents",nullptr,0},{28,"modDecay","Mod Decay","timecents",nullptr,0},{29,"modSustain","Mod Sustain (reduction)","0.1 percent",nullptr,0},{30,"modRelease","Mod Release","timecents",nullptr,0},
 {7,"envPitch","Mod Envelope Pitch","cents",nullptr,0},{11,"envFilter","Mod Envelope Filter","cents",nullptr,0},
 {23,"vibDelay","Vibrato Delay","timecents",nullptr,0},{24,"vibFreq","Vibrato Frequency","cents",nullptr,0},{6,"vibPitch","Vibrato Pitch","cents",nullptr,0},
 {21,"lfoDelay","Mod LFO Delay","timecents",nullptr,0},{22,"lfoFreq","Mod LFO Frequency","cents",nullptr,0},{10,"lfoFilter","Mod LFO Filter","cents",nullptr,0},{13,"lfoVolume","Mod LFO Volume","centibels",nullptr,0},{5,"lfoPitch","Mod LFO Pitch","cents",nullptr,0},
 {15,"chorus","Chorus Send","0.1 percent",nullptr,0},{16,"reverb","Reverb Send","0.1 percent",nullptr,0},
 {39,"ampHoldKey","Amp Hold Key Scaling","timecents/key",nullptr,0},{40,"ampDecayKey","Amp Decay Key Scaling","timecents/key",nullptr,0},{31,"modHoldKey","Mod Hold Key Scaling","timecents/key",nullptr,0},{32,"modDecayKey","Mod Decay Key Scaling","timecents/key",nullptr,0}};
inline const ModDestination* modDestination(int id){for(const auto& d:modDestinations)if(d.id==id)return &d;return nullptr;}
inline int sfzAmountLimit(int dest){return dest==48?960:dest==17?1000:dest==9?400:12000;}
inline bool validMod(const Modulation& m){auto* d=modDestination(m.destination);if(!d||m.amount< -32768||m.amount>32767)return false;return m.sfz?d->sfzOpcode&&std::abs(m.amount)<=sfzAmountLimit(m.destination)&&m.source>=128&&m.source<248&&validCC(m.source-128)&&m.secondary==0&&m.transform==0:validSource(m.source)&&validSource(m.secondary,true)&&(m.transform==0||m.transform==2);}
// Keep original 16-bit records even if the current synthesizer cannot use them.
inline bool storedMod(const Modulation& m){return m.sfz?validMod(m):m.source>=0&&m.source<=65535&&m.secondary>=0&&m.secondary<=65535&&m.destination>=0&&m.destination<=65535&&m.transform>=0&&m.transform<=65535&&m.amount>=-32768&&m.amount<=32767;}
inline bool sameModIdentity(const Modulation& a,const Modulation& b){return a.sfz==b.sfz&&a.source==b.source&&a.destination==b.destination&&a.secondary==b.secondary;}
struct NativeGenerator { int id=0, value=0, baseline=0; bool operator==(const NativeGenerator& o)const{return std::tie(id,value,baseline)==std::tie(o.id,o.value,o.baseline);} };
struct Zone {
    std::vector<Modulation> mods;
    std::vector<NativeGenerator> nativeGenerators; // exact SF2 values while the corresponding UI value is unchanged
    int sample=0,root=60,low=0,high=127,lowVel=1,highVel=127,level=0,pan=0,pitch=0; // level: hundredths of audible dB; pan: %, pitch: cents
    int startFrame=0,endFrame=-1,loopMode=0,loopStart=0,loopEnd=-1; // inclusive frame indices; -1 = sample end
    int ampDelay=0,ampAttack=0,ampHold=0,ampDecay=0,ampSustain=100,ampRelease=5; // ms, percent
    int cutoff=19912,resonance=0; // Hz, tenths dB
    int modDelay=0,modAttack=0,modHold=0,modDecay=0,modSustain=100,modRelease=0;
    int envPitch=0,envFilter=0; // cents
    int vibDelay=0,vibFreq=5000,vibPitch=0; // ms, mHz, cents
    int lfoDelay=0,lfoFreq=5000,lfoFilter=0,lfoVolume=0; // ms, mHz, cents, tenths dB
    int choke=0,chokeTarget=0,reverb=0,chorus=0,keyTrack=100;
    // SFZ-specific synthesis and region conditions. Kept in projects even in SF2 mode.
    int seqLength=1,seqPosition=1,randomLow=0,randomHigh=1000,trigger=0;
    int offMode=0,offTime=6,filterType=0,ampVelTrack=100,filterVelTrack=0;
    int bendUp=200,bendDown=-200,pitchRandom=0,ampRandom=0,delayRandom=0,offsetRandom=0;
    int stereoWidth=100,stereoPosition=0,filterKeyTrack=0,filterKeyCenter=60;
    int notePolyphony=0,sustainSwitch=1;
    int fixedKey=-1,fixedVelocity=-1;
    int lfoPitch=0,ampHoldKey=0,ampDecayKey=0,modHoldKey=0,modDecayKey=0;
};
enum class Format {sf2,sfz};
struct ZoneParam { const char* name; const char* key; int Zone::*member; int lo,hi,def; const char* unit; bool sfzOnly=false; bool sf2Only=false; };
inline constexpr ZoneParam zoneParams[]={
 {"Sample","sample",&Zone::sample,0,int(maxSamples-1),0,""},
 {"Root Key","root",&Zone::root,0,127,60,""}, {"Low Key","low",&Zone::low,0,127,0,""}, {"High Key","high",&Zone::high,0,127,127,""},
 {"Low Velocity","lowVel",&Zone::lowVel,1,127,1,""}, {"High Velocity","highVel",&Zone::highVel,1,127,127,""}, {"Level","level",&Zone::level,-14400,4800,0,"0.01 dB"}, {"Pan","pan",&Zone::pan,-100,100,0,"percent"},
 {"Pitch","pitch",&Zone::pitch,-4800,4800,0,"cents"}, {"Key Tracking","keyTrack",&Zone::keyTrack,0,1200,100,"percent"},
 {"Sample Start","startFrame",&Zone::startFrame,0,((std::numeric_limits<int>::max)()-1),0,"frames"}, {"Sample End","endFrame",&Zone::endFrame,-1,((std::numeric_limits<int>::max)()-1),-1,"frames"},
 {"Loop Mode","loopMode",&Zone::loopMode,0,3,0,""}, {"Loop Start","loopStart",&Zone::loopStart,0,((std::numeric_limits<int>::max)()-1),0,"frames"}, {"Loop End","loopEnd",&Zone::loopEnd,-1,((std::numeric_limits<int>::max)()-1),-1,"frames"},
 {"Choke Group","choke",&Zone::choke,0,127,0,""},
 {"Amp Delay","ampDelay",&Zone::ampDelay,0,18000,0,"ms"}, {"Amp Attack","ampAttack",&Zone::ampAttack,0,100000,0,"ms"}, {"Amp Hold","ampHold",&Zone::ampHold,0,18000,0,"ms"}, {"Amp Decay","ampDecay",&Zone::ampDecay,0,100000,0,"ms"}, {"Amp Sustain","ampSustain",&Zone::ampSustain,0,100,100,"percent"}, {"Amp Release","ampRelease",&Zone::ampRelease,0,100000,5,"ms"},
 {"Filter Cutoff","cutoff",&Zone::cutoff,20,19912,19912,"Hz"}, {"Filter Resonance","resonance",&Zone::resonance,0,960,0,"0.1 dB"},
 {"Mod Delay","modDelay",&Zone::modDelay,0,18000,0,"ms"}, {"Mod Attack","modAttack",&Zone::modAttack,0,100000,0,"ms"}, {"Mod Hold","modHold",&Zone::modHold,0,18000,0,"ms"}, {"Mod Decay","modDecay",&Zone::modDecay,0,100000,0,"ms"}, {"Mod Sustain","modSustain",&Zone::modSustain,0,100,100,"percent"}, {"Mod Release","modRelease",&Zone::modRelease,0,100000,0,"ms"}, {"Mod Envelope Pitch","envPitch",&Zone::envPitch,-12000,12000,0,"cents"}, {"Mod Envelope Filter","envFilter",&Zone::envFilter,-12000,12000,0,"cents"},
 {"Vibrato Delay","vibDelay",&Zone::vibDelay,0,18000,0,"ms"}, {"Vibrato Frequency","vibFreq",&Zone::vibFreq,1,110000,5000,"mHz"}, {"Vibrato Pitch","vibPitch",&Zone::vibPitch,-12000,12000,0,"cents"},
 {"Mod LFO Delay","lfoDelay",&Zone::lfoDelay,0,18000,0,"ms"}, {"Mod LFO Frequency","lfoFreq",&Zone::lfoFreq,1,110000,5000,"mHz"}, {"Mod LFO Filter","lfoFilter",&Zone::lfoFilter,-12000,12000,0,"cents"}, {"Mod LFO Volume","lfoVolume",&Zone::lfoVolume,-960,960,0,"0.1 dB"}, {"Reverb Send","reverb",&Zone::reverb,0,100,0,"percent"}, {"Chorus Send","chorus",&Zone::chorus,0,100,0,"percent"}, {"Choke Target","chokeTarget",&Zone::chokeTarget,0,127,0,"",true},
 {"Mod LFO Pitch","lfoPitch",&Zone::lfoPitch,-12000,12000,0,"cents"},
 {"Amp Hold Key Scaling","ampHoldKey",&Zone::ampHoldKey,-1200,1200,0,"timecents/key",false,true}, {"Amp Decay Key Scaling","ampDecayKey",&Zone::ampDecayKey,-1200,1200,0,"timecents/key",false,true},
 {"Mod Hold Key Scaling","modHoldKey",&Zone::modHoldKey,-1200,1200,0,"timecents/key",false,true}, {"Mod Decay Key Scaling","modDecayKey",&Zone::modDecayKey,-1200,1200,0,"timecents/key",false,true},
 {"Fixed MIDI Key","fixedKey",&Zone::fixedKey,-1,127,-1,"",false,true},{"Fixed Velocity","fixedVelocity",&Zone::fixedVelocity,-1,127,-1,"",false,true},
 {"Round Robin Length","seqLength",&Zone::seqLength,1,100,1,"",true}, {"Round Robin Position","seqPosition",&Zone::seqPosition,1,100,1,"",true},
 {"Random Low","randomLow",&Zone::randomLow,0,1000,0,"0.1 percent",true}, {"Random High","randomHigh",&Zone::randomHigh,0,1000,1000,"0.1 percent",true},
 {"Trigger","trigger",&Zone::trigger,0,3,0,"",true}, {"Choke Mode","offMode",&Zone::offMode,0,2,0,"",true}, {"Choke Time","offTime",&Zone::offTime,0,100000,6,"ms",true},
 {"Filter Type","filterType",&Zone::filterType,0,5,0,"",true}, {"Amp Velocity Tracking","ampVelTrack",&Zone::ampVelTrack,-100,100,100,"percent",true},
 {"Filter Velocity Tracking","filterVelTrack",&Zone::filterVelTrack,-9600,9600,0,"cents",true}, {"Bend Up","bendUp",&Zone::bendUp,-9600,9600,200,"cents",true}, {"Bend Down","bendDown",&Zone::bendDown,-9600,9600,-200,"cents",true},
 {"Pitch Random","pitchRandom",&Zone::pitchRandom,0,9600,0,"cents",true}, {"Amp Random","ampRandom",&Zone::ampRandom,0,240,0,"0.1 dB",true},
 {"Delay Random","delayRandom",&Zone::delayRandom,0,100000,0,"ms",true}, {"Offset Random","offsetRandom",&Zone::offsetRandom,0,((std::numeric_limits<int>::max)()-1),0,"frames",true},
 {"Stereo Width","stereoWidth",&Zone::stereoWidth,-100,100,100,"percent",true}, {"Stereo Position","stereoPosition",&Zone::stereoPosition,-100,100,0,"percent",true},
 {"Filter Key Tracking","filterKeyTrack",&Zone::filterKeyTrack,-1200,1200,0,"cents/key",true}, {"Filter Key Center","filterKeyCenter",&Zone::filterKeyCenter,0,127,60,"",true},
 {"Note Polyphony","notePolyphony",&Zone::notePolyphony,0,128,0,"",true}, {"Sustain Switch","sustainSwitch",&Zone::sustainSwitch,0,1,1,"",true}
};
inline int lastFrame(const Sample& s){return (std::max)(0,s.frames-1);}
inline int effectiveEnd(const Zone& z,const Sample& s){return z.endFrame<0?lastFrame(s):z.endFrame;}
inline int effectiveLoopEnd(const Zone& z,const Sample& s){return z.loopEnd<0?effectiveEnd(z,s):z.loopEnd;}
inline void clampFrames(Zone& z,const Sample& s,Format format=Format::sf2){
    z.startFrame=std::clamp(z.startFrame,0,lastFrame(s));
    if(z.endFrame>=0)z.endFrame=std::clamp(z.endFrame,z.startFrame,lastFrame(s));
    z.offsetRandom=std::clamp(z.offsetRandom,0,effectiveEnd(z,s)-z.startFrame);
    const bool nativeLoop=format==Format::sf2&&(z.loopMode==1||z.loopMode==2);
    z.loopStart=std::clamp(z.loopStart,nativeLoop?0:z.startFrame,nativeLoop?lastFrame(s):effectiveEnd(z,s));
    if(z.loopEnd>=0)z.loopEnd=std::clamp(z.loopEnd,z.loopStart,nativeLoop?lastFrame(s):effectiveEnd(z,s));
}
inline bool sameSamples(const std::vector<Sample>& a,const std::vector<Sample>& b){if(a.size()!=b.size())return false;for(size_t i=0;i<a.size();++i)if(a[i].bytes!=b[i].bytes)return false;return true;}
enum class Mapping {layer,chromatic,multisample,velocity};
inline uint64_t fingerprint(const Blob& data) {
    uint64_t h=14695981039346656037ull;
    for(auto c:data) {h^=c;h*=1099511628211ull;}
    return h;
}
inline std::string hashText(uint64_t h) {std::ostringstream s;s<<std::hex<<std::setw(16)<<std::setfill('0')<<h;return s.str();}
inline bool extensionOK(const std::string& x) {return x=="wav"||x=="aif"||x=="aiff"||x=="flac";}
inline std::string sampleFilename(size_t i,const Sample& s) {std::ostringstream out;out<<"sample"<<std::setw(4)<<std::setfill('0')<<i+1<<'.'<<s.extension;return out.str();}
inline int Zone::* nativeGeneratorMember(int id);
inline constexpr int sf2MinLevel=-5760;
struct Project {
    std::string name="New Instrument";
    Format format=Format::sf2;
    std::vector<Sample> samples;
    std::vector<Zone> zones;
    size_t bytes() const {size_t n=0;for(auto& s:samples)if(s.bytes)n+=s.bytes->size();return n;}
    void validate(bool needZones=false) const {
        require(!name.empty()&&name.size()<=256,"Invalid instrument name");
        require(format==Format::sf2||format==Format::sfz,"Invalid instrument format");
        require(samples.size()<=maxSamples&&zones.size()<=maxZones,"Instrument project size limit exceeded");
        require(!needZones||!zones.empty(),"Import or add a zone first");
        for(const auto& s:samples) require(s.bytes&&!s.bytes->empty()&&s.bytes->size()<=maxSampleBytes&&extensionOK(s.extension)&&!s.name.empty()&&s.name.size()<=1024&&s.root>=0&&s.root<=127,"Invalid sample resource");
        for(const auto& z:zones){
            require(z.mods.size()<=maxZoneMods,"Too many zone modulators");
            require(format!=Format::sf2||(z.level>=sf2MinLevel&&z.level<=0),"Invalid SF2 level");
            require(z.nativeGenerators.size()<=maxNativeGenerators,"Too many exact SF2 generators");std::set<int> nativeIds;for(const auto& g:z.nativeGenerators){auto member=nativeGeneratorMember(g.id);require(member&&g.value>=-32768&&g.value<=32767&&nativeIds.insert(g.id).second,"Invalid exact SF2 generator");}
            for(size_t i=0;i<z.mods.size();++i){require(storedMod(z.mods[i]),"Invalid modulator");for(size_t j=0;j<i;++j)require(!sameModIdentity(z.mods[i],z.mods[j]),"Duplicate modulator");}
            for(const auto& param:zoneParams)require(z.*param.member>=param.lo&&z.*param.member<=param.hi,"Invalid zone parameter");
            require(z.sample>=0&&size_t(z.sample)<samples.size()&&z.low<=z.high&&z.lowVel<=z.highVel&&z.seqPosition<=z.seqLength&&z.randomLow<=z.randomHigh,"Invalid zone mapping");
            const auto& sample=samples[size_t(z.sample)];if(sample.frames>0){auto fixed=z;clampFrames(fixed,sample,format);require(fixed.startFrame==z.startFrame&&fixed.endFrame==z.endFrame&&fixed.loopStart==z.loopStart&&fixed.loopEnd==z.loopEnd&&fixed.offsetRandom==z.offsetRandom,"Invalid sample or loop bounds");}
        }
    }
    int addSample(Sample s) {
        require(s.bytes&&!s.bytes->empty()&&s.bytes->size()<=maxSampleBytes&&extensionOK(s.extension),"Invalid sample data");
        s.hash=fingerprint(*s.bytes);
        for(size_t i=0;i<samples.size();++i) if(samples[i].hash==s.hash&&samples[i].bytes->size()==s.bytes->size()&&*samples[i].bytes==*s.bytes) return int(i);
        require(samples.size()<maxSamples,"Instrument sample count limit exceeded");
        samples.push_back(std::move(s));return int(samples.size()-1);
    }
    void addZones(const std::vector<int>& ids,Mapping mode,int start=60) {
        require(!ids.empty()&&ids.size()<=maxZones-zones.size(),"Too many zones");
        for(int i:ids)require(i>=0&&size_t(i)<samples.size(),"Invalid sample index");
        require(start>=0&&start<=127,"Invalid mapping start note");
        require(mode!=Mapping::chromatic||ids.size()<=size_t(128-start),"Chromatic mapping exceeds MIDI note 127");
        require(mode!=Mapping::velocity||ids.size()<=127,"Too many velocity layers");
        auto sorted=ids;
        if(mode==Mapping::multisample) {
            std::stable_sort(sorted.begin(),sorted.end(),[&](int a,int b){return samples[size_t(a)].root<samples[size_t(b)].root;});
            // Equal roots are grouped as layers with the same key range.
        }
        for(size_t i=0;i<sorted.size();++i) {
            Zone z;z.sample=sorted[i];z.root=samples[size_t(z.sample)].root;
            if(mode==Mapping::chromatic) z.root=z.low=z.high=start+int(i);
            else if(mode==Mapping::velocity){z.lowVel=1+int(i*127/sorted.size());z.highVel=int((i+1)*127/sorted.size());}
            else if(mode==Mapping::multisample) {
                size_t a=i,b=i;while(a>0&&samples[size_t(sorted[a-1])].root==z.root)--a;while(b+1<sorted.size()&&samples[size_t(sorted[b+1])].root==z.root)++b;
                if(a>0)z.low=(samples[size_t(sorted[a-1])].root+z.root)/2+1;
                if(b+1<sorted.size())z.high=(z.root+samples[size_t(sorted[b+1])].root)/2;
            }
            zones.push_back(z);
        }
    }
    bool removeSample(size_t index) {
        if(index>=samples.size()||std::any_of(zones.begin(),zones.end(),[&](const Zone& z){return size_t(z.sample)==index;}))return false;
        samples.erase(samples.begin()+index);for(auto& z:zones)if(size_t(z.sample)>index)--z.sample;return true;
    }
};
inline bool sameSound(const Project& a,const Project& b){
    if(a.format!=b.format||!sameSamples(a.samples,b.samples)||a.zones.size()!=b.zones.size())return false;
    for(size_t i=0;i<a.zones.size();++i){if(a.zones[i].mods!=b.zones[i].mods||a.zones[i].nativeGenerators!=b.zones[i].nativeGenerators)return false;for(const auto& param:zoneParams)if(a.zones[i].*param.member!=b.zones[i].*param.member)return false;}
    return true;
}
// A project library holds independent editable programs. Audio blobs remain shared.
using Address=std::pair<int,int>;
using Library=std::map<Address,Project>;
inline bool addressInSelection(Address candidate,Address selected,bool bank){return candidate.first==selected.first&&(bank||candidate.second==selected.second);}
inline size_t librarySlotCount(const Library& programs,Address addr,bool bank){if(!bank)return programs.count(addr);size_t n=0;for(auto it=programs.lower_bound({addr.first,0});it!=programs.end()&&it->first.first==addr.first;++it)++n;return n;}
inline size_t eraseLibrarySlots(Library& programs,Address addr,bool bank){if(!bank)return programs.erase(addr);auto first=programs.lower_bound({addr.first,0}),last=programs.upper_bound({addr.first,127});const auto n=size_t(std::distance(first,last));programs.erase(first,last);return n;}

// Navigate every MIDI address, including empty slots, without wrapping.
inline std::optional<Address> adjacentProgram(Address from,int direction,bool bank){
    if(direction==0||from.first<0||from.first>128||from.second<0||from.second>127)return std::nullopt;
    auto dest=from;auto& index=bank?dest.first:dest.second;
    index+=direction>0?1:-1;
    if(index<0||index>(bank?128:127))return std::nullopt;
    return dest;
}
// Loading an empty slot creates a working draft, never a library entry.
inline Project workingProgramAt(const Library& programs,Address addr,Format format){
    auto it=programs.find(addr);if(it!=programs.end())return it->second;
    Project next;next.format=format;return next;
}
// Check editor data as well as audio so that a renamed or otherwise changed
// draft cannot be silently discarded by fast navigation.
inline bool sameEditableProgram(const Project& a,const Project& b){
    if(a.name!=b.name||!sameSound(a,b))return false;
    for(size_t i=0;i<a.samples.size();++i){const auto& x=a.samples[i];const auto& y=b.samples[i];
        if(x.name!=y.name||x.extension!=y.extension||x.root!=y.root||x.frames!=y.frames)return false;
    }
    return true;
}
inline std::optional<Address> matchingProgram(const Library& programs,const Project& work,Address preferred){
    auto it=programs.find(preferred);if(it!=programs.end()&&sameEditableProgram(work,it->second))return it->first;
    for(const auto& item:programs)if(item.first!=preferred&&sameEditableProgram(work,item.second))return item.first;
    return std::nullopt;
}
struct PackedLibrary {Project pool;std::vector<std::vector<int>> refs;};
inline PackedLibrary packLibrary(const Project& draft,const Library& programs){
    PackedLibrary out;out.pool.format=draft.format;out.pool.name=draft.name;draft.validate();size_t zones=0;
    std::map<const Blob*,int> pointers;std::multimap<uint64_t,int> hashes;
    auto intern=[&](const Sample& sample){auto ptr=pointers.find(sample.bytes.get());if(ptr!=pointers.end())return ptr->second;auto range=hashes.equal_range(sample.hash);for(auto it=range.first;it!=range.second;++it){const auto& other=out.pool.samples[size_t(it->second)];if(other.bytes->size()==sample.bytes->size()&&*other.bytes==*sample.bytes){pointers.emplace(sample.bytes.get(),it->second);return it->second;}}require(out.pool.samples.size()<maxSamples,"Library sample limit exceeded");int id=int(out.pool.samples.size());out.pool.samples.push_back(sample);pointers.emplace(sample.bytes.get(),id);hashes.emplace(sample.hash,id);return id;};
    auto collect=[&](const Project& q){q.validate();std::vector<int> refs;for(const auto& sample:q.samples)refs.push_back(intern(sample));out.refs.push_back(std::move(refs));};
    collect(draft);for(const auto& item:programs){require(item.first.first>=0&&item.first.first<=128&&item.first.second>=0&&item.first.second<=127,"Invalid program address");require(!item.second.zones.empty()&&item.second.zones.size()<=maxLibraryZones-zones,"Library zone limit exceeded");zones+=item.second.zones.size();collect(item.second);}return out;
}
inline Project compactProgram(const Project& q){q.validate(true);Project p;p.name=q.name;p.format=q.format;std::map<int,int> ids;for(const auto& z:q.zones){auto it=ids.find(z.sample);if(it==ids.end()){int id=int(p.samples.size());p.samples.push_back(q.samples[size_t(z.sample)]);it=ids.emplace(z.sample,id).first;}auto copy=z;copy.sample=it->second;p.zones.push_back(std::move(copy));}p.validate(true);return p;}
inline void storeProgram(Library& programs,const Project& draft,Address addr,bool replace){
    require(addr.first>=0&&addr.first<=128&&addr.second>=0&&addr.second<=127,"Invalid program address");require(replace||!programs.count(addr),"Program already exists");auto next=programs;next[addr]=compactProgram(draft);auto packed=packLibrary(draft,next);size_t i=1;for(auto& item:next){const auto& refs=packed.refs.at(i++);for(size_t n=0;n<refs.size();++n)item.second.samples[n].bytes=packed.pool.samples[size_t(refs[n])].bytes;}programs=std::move(next);
}
inline Project remapProgram(const Project& q,const Project& pool,const std::vector<int>& refs){Project out=q;out.samples=pool.samples;for(auto& z:out.zones)z.sample=refs.at(size_t(z.sample));return out;}
// FluidSynth default SF2 loader applies 0.4 to initial attenuation only.
// The editor stores audible gain, not the pre-scaled file generator.
inline int legacyLevel(int oldDb,Format f){return oldDb*(f==Format::sf2?40:100);}
inline int sf2FileAttenuation(int level){return sfzexport::clampRound(-level/4.0,0,1440);}
inline double sf2VoiceAttenuation(int level){return sf2FileAttenuation(level)*0.4;}
inline int Zone::* nativeGeneratorMember(int id){switch(id){
case 17:return &Zone::pan;case 8:return &Zone::cutoff;case 15:return &Zone::chorus;case 16:return &Zone::reverb;
case 33:return &Zone::ampDelay;case 34:return &Zone::ampAttack;case 35:return &Zone::ampHold;case 36:return &Zone::ampDecay;case 37:return &Zone::ampSustain;case 38:return &Zone::ampRelease;
case 25:return &Zone::modDelay;case 26:return &Zone::modAttack;case 27:return &Zone::modHold;case 28:return &Zone::modDecay;case 29:return &Zone::modSustain;case 30:return &Zone::modRelease;
case 46:return &Zone::fixedKey;case 47:return &Zone::fixedVelocity;case 5:return &Zone::lfoPitch;case 6:return &Zone::vibPitch;case 7:return &Zone::envPitch;case 9:return &Zone::resonance;case 10:return &Zone::lfoFilter;case 11:return &Zone::envFilter;case 13:return &Zone::lfoVolume;
case 31:return &Zone::modHoldKey;case 32:return &Zone::modDecayKey;case 39:return &Zone::ampHoldKey;case 40:return &Zone::ampDecayKey;case 48:return &Zone::level;case 51:case 52:return &Zone::pitch;case 56:return &Zone::keyTrack;
case 21:return &Zone::lfoDelay;case 22:return &Zone::lfoFreq;case 23:return &Zone::vibDelay;case 24:return &Zone::vibFreq;default:return nullptr;}}
inline std::map<int,int> activeNativeGenerators(const Zone& z){std::map<int,int> out;for(const auto& g:z.nativeGenerators){auto m=nativeGeneratorMember(g.id);if(m&&z.*m==g.baseline)out.emplace(g.id,g.value);}return out;}
inline sfzexport::Ops zoneOps(const Zone& z,const std::string& path,Format fmt=Format::sf2) {
    sfzexport::Ops o={{"sample",path},{"pitch_keycenter",std::to_string(z.root)},{"lokey",std::to_string(z.low)},{"hikey",std::to_string(z.high)},{"lovel",std::to_string(z.lowVel)},{"hivel",std::to_string(z.highVel)},{"volume",std::to_string(z.level/100.0)},{"pan",std::to_string(z.pan)},{"tune",std::to_string(z.pitch)}};
    auto set=[&](const char* k,auto v){o[k]=std::to_string(v);};
    if(fmt==Format::sfz&&z.level==-14400)o["amplitude"]="0";
    set("pitch_keytrack",z.keyTrack);set("offset",z.startFrame);if(z.endFrame>=0)set("end",z.endFrame);
    o["loop_mode"]=z.loopMode==1?"loop_continuous":z.loopMode==2?"loop_sustain":z.loopMode==3&&fmt==Format::sfz?"one_shot":"no_loop";
    if(z.loopMode==1||z.loopMode==2){set("loop_start",z.loopStart);if(z.loopEnd>=0)set("loop_end",z.loopEnd);else if(z.endFrame>=0)set("loop_end",z.endFrame);}
    set("ampeg_delay",z.ampDelay/1000.0);set("ampeg_attack",z.ampAttack/1000.0);set("ampeg_hold",z.ampHold/1000.0);set("ampeg_decay",z.ampDecay/1000.0);set("ampeg_sustain",z.ampSustain);set("ampeg_release",z.ampRelease/1000.0);
    if(fmt==Format::sf2||z.cutoff!=19912||z.resonance||z.envFilter||z.lfoFilter){set("cutoff",z.cutoff);o["fil_type"]="lpf_2p";set("resonance",z.resonance/10.0);}
    auto env=[&](const std::string& prefix,int depth){o[prefix+"depth"]=std::to_string(depth);o[prefix+"delay"]=std::to_string(z.modDelay/1000.0);o[prefix+"attack"]=std::to_string(z.modAttack/1000.0);o[prefix+"hold"]=std::to_string(z.modHold/1000.0);o[prefix+"decay"]=std::to_string(z.modDecay/1000.0);o[prefix+"sustain"]=std::to_string(z.modSustain);o[prefix+"release"]=std::to_string(z.modRelease/1000.0);};
    if(z.envPitch)env("pitcheg_",z.envPitch);if(z.envFilter)env("fileg_",z.envFilter);
    if(z.vibPitch){set("pitchlfo_delay",z.vibDelay/1000.0);set("pitchlfo_freq",z.vibFreq/1000.0);set("pitchlfo_depth",z.vibPitch);}
    if(z.lfoFilter){set("fillfo_delay",z.lfoDelay/1000.0);set("fillfo_freq",z.lfoFreq/1000.0);set("fillfo_depth",z.lfoFilter);}
    if(z.lfoVolume){set("amplfo_delay",z.lfoDelay/1000.0);set("amplfo_freq",z.lfoFreq/1000.0);set("amplfo_depth",z.lfoVolume/10.0);}
    if(z.choke)set("group",z.choke);int target=fmt==Format::sf2?z.choke:z.chokeTarget;if(target)set("off_by",target);
    if(z.reverb)set("effect1",z.reverb);if(z.chorus)set("effect2",z.chorus);
    if(fmt==Format::sf2){
        if(z.lfoPitch){set("lsfx_mod_lfo_pitch",z.lfoPitch);set("lsfx_mod_lfo_freq",z.lfoFreq/1000.0);set("lsfx_mod_lfo_delay",z.lfoDelay/1000.0);}
        if(z.ampHoldKey)set("lsfx_amp_hold_key",z.ampHoldKey);if(z.ampDecayKey)set("lsfx_amp_decay_key",z.ampDecayKey);
        if(z.modHoldKey)set("lsfx_mod_hold_key",z.modHoldKey);if(z.modDecayKey)set("lsfx_mod_decay_key",z.modDecayKey);
    }
    if(fmt==Format::sfz){
        if(z.lfoPitch){set("lfo1_freq",z.lfoFreq/1000.0);set("lfo1_delay",z.lfoDelay/1000.0);set("lfo1_pitch",z.lfoPitch);}
        if(z.seqLength>1){set("seq_length",z.seqLength);set("seq_position",z.seqPosition);}
        if(z.randomLow||z.randomHigh!=1000){set("lorand",z.randomLow/1000.0);set("hirand",z.randomHigh/1000.0);}
        static constexpr const char* triggers[]={"attack","release","first","legato"};
        static constexpr const char* offModes[]={"fast","normal","time"};
        static constexpr const char* filters[]={"lpf_2p","hpf_2p","bpf_2p","brf_2p","lpf_1p","hpf_1p"};
        if(z.trigger)o["trigger"]=triggers[z.trigger];
        if(z.offMode){o["off_mode"]=offModes[z.offMode];if(z.offMode==2)set("off_time",z.offTime/1000.0);}
        if(z.filterType||z.filterVelTrack||z.filterKeyTrack){o["fil_type"]=filters[z.filterType];set("cutoff",z.cutoff);set("resonance",z.resonance/10.0);}
        if(z.ampVelTrack!=100)set("amp_veltrack",z.ampVelTrack);if(z.filterVelTrack)set("fil_veltrack",z.filterVelTrack);
        if(z.bendUp!=200)set("bend_up",z.bendUp);if(z.bendDown!=-200)set("bend_down",z.bendDown);
        if(z.pitchRandom)set("pitch_random",z.pitchRandom);if(z.ampRandom)set("amp_random",z.ampRandom/10.0);
        if(z.delayRandom)set("delay_random",z.delayRandom/1000.0);if(z.offsetRandom)set("offset_random",z.offsetRandom);
        if(z.stereoWidth!=100)set("width",z.stereoWidth);if(z.stereoPosition)set("position",z.stereoPosition);
        if(z.filterKeyTrack){set("fil_keytrack",z.filterKeyTrack);set("fil_keycenter",z.filterKeyCenter);}
        for(const auto& m:z.mods)if(m.sfz){const auto* d=modDestination(m.destination);if(d&&d->sfzOpcode){o[std::string(d->sfzOpcode)+std::to_string(m.source-128)]=std::to_string(m.amount*d->sfzScale);if(m.destination==8||m.destination==9){set("cutoff",z.cutoff);set("resonance",z.resonance/10.0);if(!o.count("fil_type"))o["fil_type"]="lpf_2p";}}}
        if(z.notePolyphony)set("note_polyphony",z.notePolyphony);if(!z.sustainSwitch)o["sustain_sw"]="off";
    }
    return o;
}
inline std::vector<sfzexport::Region> regions(const Project& p) {
    p.validate(true);std::vector<sfzexport::Region> r;r.reserve(p.zones.size());
    for(const auto& z:p.zones){sfzexport::Region reg{zoneOps(z,sampleFilename(size_t(z.sample),p.samples[size_t(z.sample)]),p.format),{}};if(p.format==Format::sf2){reg.editorAttenuation=sf2FileAttenuation(z.level);reg.exactGenerators=activeNativeGenerators(z);if(z.fixedKey>=0&&!reg.exactGenerators.count(46))reg.exactGenerators[46]=z.fixedKey;if(z.fixedVelocity>=0&&!reg.exactGenerators.count(47))reg.exactGenerators[47]=z.fixedVelocity;}if(p.format==Format::sf2)for(const auto& m:z.mods)if(!m.sfz)reg.nativeMods.push_back({m.source,m.destination,m.amount,m.secondary,m.transform});if(p.format==Format::sfz&&z.lfoPitch){reg.ops.erase("lfo1_pitch");reg.ops.erase("lfo1_freq");reg.ops.erase("lfo1_delay");reg.ops["lsfx_mod_lfo_pitch"]=std::to_string(z.lfoPitch);reg.ops["lsfx_mod_lfo_freq"]=std::to_string(z.lfoFreq/1000.0);reg.ops["lsfx_mod_lfo_delay"]=std::to_string(z.lfoDelay/1000.0);}r.push_back(std::move(reg));}
    return r;
}
inline std::string sfzText(const Project& p,const std::vector<std::string>* names=nullptr) {
    p.validate(true);std::ostringstream out;out<<"// Created with LSFX Instrument Editor\n";
    for(const auto& z:p.zones) {auto& sample=p.samples[size_t(z.sample)];auto ops=zoneOps(z,names?names->at(size_t(z.sample)):"Samples/"+sampleFilename(size_t(z.sample),sample),Format::sfz);if(p.format==Format::sf2){
        // SF2 exclusive class is symmetrical, unlike SFZ group/off_by.
        if(z.choke)ops["off_by"]=std::to_string(z.choke);
        ops["cutoff"]=std::to_string(z.cutoff);ops["fil_type"]="lpf_2p";ops["resonance"]=std::to_string(z.resonance/10.0);
        const auto native=activeNativeGenerators(z);if(auto g=native.find(48);g!=native.end())ops["volume"]=std::to_string(-std::clamp(g->second,0,1440)*.04);
        if(auto g=native.find(37);g!=native.end())ops["ampeg_sustain"]=std::to_string(100*std::pow(10.0,-g->second/200.0));
        // Approximate simple native linear, unipolar MIDI CC routes; more complex
        // curves, bipolar routes and secondary sources have no direct equivalent here.
        for(const auto& m:z.mods)if(!m.sfz&&m.source>=128&&m.source<=255&&m.secondary==0&&m.transform==0){
            if(const auto* d=modDestination(m.destination);d&&d->sfzOpcode){double scale=d->sfzScale;if(m.destination==48)scale=-.1;else if(m.destination==17)scale=.2;ops[std::string(d->sfzOpcode)+std::to_string(m.source-128)]=std::to_string(m.amount*scale);}}
        if(z.fixedKey>=0){ops["pitch_keytrack"]="0";ops["tune"]=std::to_string(z.pitch+(z.fixedKey-z.root)*z.keyTrack);}
        }if((z.loopMode==1||z.loopMode==2)&&sample.frames>0)ops["loop_end"]=std::to_string(effectiveLoopEnd(z,sample));out<<"<region> ";for(const auto& kv:ops)out<<kv.first<<'='<<kv.second<<' ';out<<'\n';}
    return out.str();
}
inline void writeNew(const Path& path,const void* bytes,size_t size) {
    require(!std::filesystem::exists(path),"Destination already exists; choose a new name");
    std::ofstream out(path,std::ios::binary);require(bool(out),"Cannot create file");out.write(static_cast<const char*>(bytes),std::streamsize(size));out.close();require(bool(out),"Cannot write file");
}
// Large projects use a lossless sequential container rather than exceeding
// classic ZIP offsets. The manifest is unchanged and gives each sample size,
// order and fingerprint. Small projects keep the existing ZIP format.
inline constexpr char rawProjectMagic[]="LSFXRAW1";
inline void writeRawProject(std::ostream& out,const std::string& manifest,const Project& pool){
    require(!manifest.empty()&&manifest.size()<=512ull*1024*1024,"Invalid large project manifest");
    out.write(rawProjectMagic,8);uint64_t n=manifest.size();for(int i=0;i<8;++i)out.put(char((n>>(8*i))&255));
    out.write(manifest.data(),std::streamsize(manifest.size()));require(bool(out),"Cannot write project manifest");
    for(const auto& sample:pool.samples){require(sample.bytes&&!sample.bytes->empty(),"Invalid project sample");
        for(size_t pos=0;pos<sample.bytes->size();){auto count=(std::min)(size_t(1024*1024),sample.bytes->size()-pos);out.write(reinterpret_cast<const char*>(sample.bytes->data()+pos),std::streamsize(count));require(bool(out),"Cannot write project sample");pos+=count;}}
}
// A private, disposable playback mirror of immutable project audio. sfizz can
// use its native decoder and disk streaming rather than an enormous base64
// document. Only the worker owns this directory; never use a source path.
class SfzPreviewFiles {
    Path directory; std::vector<Sample> samples; std::set<int> written;
public:
    explicit SfzPreviewFiles(Path dir):directory(std::move(dir)) {
        require(std::filesystem::create_directory(directory),"Cannot create private SFZ preview directory");
        try{require(std::filesystem::create_directory(directory/"Samples"),"Cannot create preview Samples folder");}
        catch(...){std::error_code ec;std::filesystem::remove_all(directory,ec);throw;}
    }
    ~SfzPreviewFiles(){std::error_code ec;std::filesystem::remove_all(directory,ec);}
    SfzPreviewFiles(const SfzPreviewFiles&)=delete; SfzPreviewFiles& operator=(const SfzPreviewFiles&)=delete;
    Path prepare(const Project& p){
        p.validate(true);require(p.format==Format::sfz,"Invalid SFZ preview format");
        if(samples.empty())samples=p.samples;else require(sameSamples(samples,p.samples),"Preview sample set changed");
        std::set<int> used;for(const auto& z:p.zones)used.insert(z.sample);
        for(int i:used)if(!written.count(i)){
            const auto& sample=p.samples[size_t(i)];auto dest=directory/"Samples"/sampleFilename(size_t(i),sample);
            try{writeNew(dest,sample.bytes->data(),sample.bytes->size());written.insert(i);}
            catch(...){std::error_code ec;std::filesystem::remove(dest,ec);throw;}
        }
        auto dest=directory/"preview.sfz";auto text=sfzText(p);
        std::ofstream out(dest,std::ios::binary|std::ios::trunc);require(bool(out),"Cannot create SFZ preview definition");
        out.write(text.data(),std::streamsize(text.size()));out.close();require(bool(out),"Cannot write SFZ preview definition");return dest;
    }
};
// Destination is a NEW directory; only referenced samples are copied.
inline Path exportSFZ(const Project& p,const Path& directory,const std::atomic<bool>* cancel=nullptr) {
    sf2export::checkCancel(cancel);
    p.validate(true);require(std::filesystem::create_directory(directory),"SFZ destination folder already exists; choose a new name");
    try {
        require(std::filesystem::create_directory(directory/"Samples"),"Cannot create Samples folder");
        std::set<int> used;for(const auto& z:p.zones)used.insert(z.sample);
        for(int i:used){sf2export::checkCancel(cancel);const auto& s=p.samples[size_t(i)];writeNew(directory/"Samples"/sampleFilename(size_t(i),s),s.bytes->data(),s.bytes->size());}
        auto dest=directory/std::filesystem::u8path(directory.filename().u8string()+".sfz");const auto text=sfzText(p);writeNew(dest,text.data(),text.size());sf2export::checkCancel(cancel);return dest;
    } catch(...) {std::error_code ec;std::filesystem::remove_all(directory,ec);throw;}
}
// Export only committed slots, with a single shared pool. The working draft is
// deliberately excluded, even when it has uncommitted changes.
inline PackedLibrary exportPool(const Project& work,const Library& programs){Project empty;empty.format=work.format;empty.name=work.name;require(!programs.empty(),"No saved programs");return packLibrary(empty,programs);}
template<class DecodeSample>
inline void writeSF2Library(const Project& work,const Library& programs,std::ostream& out,DecodeSample decodeSample,sfzexport::Report* result=nullptr,bool highResolution=true,const std::atomic<bool>* cancel=nullptr){
    const auto packed=exportPool(work,programs);std::vector<sfzexport::Region> all;std::vector<sfzexport::ProgramSpan> spans;size_t i=1;
    for(const auto& item:programs){auto q=remapProgram(item.second,packed.pool,packed.refs.at(i++));auto rr=regions(q);spans.push_back({item.first.first,item.first.second,q.name,all.size(),rr.size()});all.insert(all.end(),std::make_move_iterator(rr.begin()),std::make_move_iterator(rr.end()));}
    std::map<Path,size_t> indices;for(size_t n=0;n<packed.pool.samples.size();++n)indices.emplace(std::filesystem::u8path(sampleFilename(n,packed.pool.samples[n])),n);
    sfzexport::Report report;sfzexport::convertRegionsToStream(all,work.name,out,[&](const Path& key){return decodeSample(packed.pool.samples.at(indices.at(key)));},report,cancel,spans,false,highResolution);require(report.regions+report.skipped==all.size(),"Library export lost zones");if(result)*result=std::move(report);else require(report.skipped==0,"Library export would omit zones");
}
inline Path exportSFZLibrary(const Project& work,const Library& programs,const Path& dir){
    require(work.format==Format::sfz,"Project is not SFZ");const auto packed=exportPool(work,programs);require(std::filesystem::create_directory(dir),"SFZ destination folder already exists; choose a new name");
    try{require(std::filesystem::create_directory(dir/"Samples"),"Cannot create Samples folder");std::vector<std::string> names;for(size_t n=0;n<packed.pool.samples.size();++n){const auto& sample=packed.pool.samples[n];auto name=sampleFilename(n,sample);names.push_back("Samples/"+name);writeNew(dir/"Samples"/name,sample.bytes->data(),sample.bytes->size());}
        std::ostringstream map;map<<"Bank,Program,File,Name\n";size_t i=1;for(const auto& item:programs){auto q=remapProgram(item.second,packed.pool,packed.refs.at(i++));std::ostringstream file;file<<"Bank"<<std::setw(3)<<std::setfill('0')<<item.first.first<<"_Program"<<std::setw(3)<<item.first.second<<".sfz";auto text=sfzText(q,&names);writeNew(dir/file.str(),text.data(),text.size());map<<item.first.first<<','<<item.first.second<<','<<file.str()<<",\"";for(char c:q.name){if(c=='"')map<<'"';map<<c;}map<<"\"\n";}
        auto text=map.str();writeNew(dir/"Programs.csv",text.data(),text.size());return dir;
    }catch(...){std::error_code ec;std::filesystem::remove_all(dir,ec);throw;}
}

}
