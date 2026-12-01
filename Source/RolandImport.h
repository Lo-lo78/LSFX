#pragma once
#include "GigImport.h"
namespace lsfx::instrument {
// Raw Roland S-series 720 KiB disks. Layout references: Roland S-330 MIDI
// implementation and s550util format descriptions (Peter Heitzer).
// Independently implemented; no external executable or sample transformation.
class RolandReader {
    Bytes disk;
    bool s50=false;
    std::map<Address,std::string> patches;
    static constexpr size_t toneBase=0x10e00, waveBase=0x12000, segmentBytes=18432, segmentFrames=12288;
    static std::string label(const Bytes& b,size_t p,size_t n){std::string s;for(size_t i=0;i<n;++i){auto c=b.at(p+i);s+=c>=32&&c<127?char(c):' ';}while(!s.empty()&&s.back()==' ')s.pop_back();return s;}
    static unsigned be24(const Bytes& b,size_t p){return (unsigned(b.at(p))<<16)|(unsigned(b.at(p+1))<<8)|b.at(p+2);}
    static int signedByte(unsigned x){return x<128?int(x):int(x)-256;}
    size_t patchOffset(int i)const{return 0xfc00+size_t(i)*(s50?512:256);}
    bool toneExists(unsigned i)const{if(i>=(s50?16u:32u))return false;size_t p=toneBase+i*128;return disk[p+15]>0&&disk[p+15]<=18&&disk[p+14]+disk[p+15]<=18&&disk[p+13]<=1&&disk[p+11]<=1&&disk[p+12]<=127;}
    Zone tone(unsigned i,SourceImport& r,std::map<unsigned,Zone>& cache){auto found=cache.find(i);if(found!=cache.end())return found->second;require(toneExists(i),"Invalid Roland tone");auto p=toneBase+i*128;auto& pr=r.project;unsigned bank=disk[p+13],seg=disk[p+14],count=disk[p+15];size_t offset=waveBase+(bank*18+seg)*segmentBytes,frames=count*segmentFrames;require(offset+count*segmentBytes<=disk.size(),"Truncated Roland waveform");unsigned start=be24(disk,p+16),end=be24(disk,p+19),loop=be24(disk,p+22);require(start<end&&end<=frames,"Invalid Roland tone sample range");unsigned mode=disk[p+25],rate=disk[p+11]?15000:30000;bool reverse=mode==3;auto w=std::make_shared<Blob>();unsigned n=end-start;tag(*w,"RIFF");add32(*w,36+n*2);tag(*w,"WAVE");tag(*w,"fmt ");add32(*w,16);add16(*w,1);add16(*w,1);add32(*w,rate);add32(*w,rate*2);add16(*w,2);add16(*w,16);tag(*w,"data");add32(*w,n*2);
        for(unsigned j=0;j<n;++j){unsigned k=reverse?end-1-j:start+j;size_t q=offset+(k/2)*3;auto a=disk[q],m=disk[q+1],b=disk[q+2];unsigned v=(k&1)?((unsigned(b)<<8)|((m&15u)<<4)):((unsigned(a)<<8)|(m&240u));add16(*w,v);}
        Zone z;z.root=disk[p+12];z.sample=int(pr.samples.size());z.pitch=100*signedByte(disk[p+35])+signedByte(disk[p+36]);z.endFrame=int(n)-1;auto nm=label(disk,p,8);if(nm.empty())nm="Tone "+std::to_string(i+1);pr.samples.push_back({nm,"wav",w,fingerprint(*w),z.root,int(n)});
        if((mode==0||mode==1)&&loop>=start&&loop+1<end){z.loopStart=int(loop-start);z.loopEnd=int(n)-1;z.loopMode=1;if(mode==1)r.warnings.insert("Roland alternating loops approximated by forward loops");}
        auto ms=[](unsigned rate){return int(std::round(5.0*std::pow(2000.0,(127-std::min(127u,rate))/127.0)));};
        // Roland TVA has eight rate/level stages, approximated by ADSR.
        unsigned sustain=std::min(7u,unsigned(disk[p+51])),last=std::min(7u,unsigned(disk[p+52]));if(last<sustain)last=sustain;z.ampAttack=ms(disk[p+54]);z.ampSustain=int(std::round(std::min(127u,unsigned(disk[p+53+sustain*2]))*100.0/127));z.ampDecay=0;for(unsigned j=1;j<=sustain;++j)z.ampDecay+=ms(disk[p+54+j*2]);z.ampRelease=0;for(unsigned j=sustain+1;j<=last;++j)z.ampRelease+=ms(disk[p+54+j*2]);if(!z.ampRelease)z.ampRelease=ms(disk[p+54+last*2]);if(mode==2)z.ampRelease=std::max(z.ampRelease,int(1000ull*n/rate));
        auto level=std::min(127u,unsigned(disk[p+71]));z.level=level?int(std::round(2000*std::log10(level/127.0))):-14400;fitImportedZone(r,z);cache.emplace(i,z);return z;
    }
public:
    static std::string signature(const Path& path){std::ifstream f(path,std::ios::binary);char h[8]={};if(!f.read(h,8)||h[0]||h[1]||h[2]||h[3])return {};return std::string(h+4,4);}
    static bool matches(const Path& p){auto s=signature(p);return s=="S-50"||s=="S550"||s=="S330";}
    explicit RolandReader(const Path& path){auto sig=signature(path);s50=sig=="S-50";require(s50||sig=="S550"||sig=="S330","Unsupported Roland disk signature");std::ifstream f(path,std::ios::binary|std::ios::ate);require(bool(f)&&f.tellg()==737280,"Invalid Roland 720 KiB disk size");disk.resize(737280);f.seekg(0);f.read(reinterpret_cast<char*>(disk.data()),disk.size());require(bool(f),"Truncated Roland disk");for(int i=0;i<(s50?8:16);++i){auto nm=label(disk,patchOffset(i),12);if(!nm.empty())patches.emplace(Address{0,i},nm);}require(!patches.empty(),"No named Roland patches found");}
    std::map<Address,std::string> catalog()const{return patches;}
    SourceImport one(Address a){SourceImport r;r.project.name=patches.at(a);r.project.format=Format::sf2;r.warnings.insert("Experimental Roland S-50/S-550: TVA envelope times, velocity mix, alternating loops and one-shot approximated; original filter, LFO and output assignment not reproduced");std::map<unsigned,Zone> cache;size_t p=patchOffset(a.second);unsigned mode=disk[p+(s50?19:15)],threshold=disk[p+(s50?20:16)];int first=s50?21:12,last=s50?108:120;size_t map=p+(s50?40:17),stride=s50?128:109;int shift=signedByte(disk[p+(s50?297:236)]);if(shift<-2||shift>2)shift=0;for(int layer=0;layer<(mode>=1&&mode<=3?2:1);++layer){auto idAt=[&](int k){return unsigned(disk[map+layer*stride+size_t(s50?k:k-first)]);};for(int k=first;k<=last;){auto id=idAt(k);int hi=k;while(hi<last&&idAt(hi+1)==id)++hi;if(toneExists(id)){auto z=tone(id,r,cache);z.low=k;z.high=hi;z.pitch+=1200*shift;auto patchLevel=std::min(127u,unsigned(disk[p+(s50?298:237)]));z.level+=patchLevel?int(std::round(2000*std::log10(patchLevel/127.0))):-14400;if(mode==1){z.lowVel=layer?std::max(1,int(threshold)):1;z.highVel=layer?127:std::min(127,int(threshold)-1);}if(z.lowVel<=z.highVel){fitImportedZone(r,z);r.project.zones.push_back(z);}}k=hi+1;}}
        if(r.project.zones.empty())throw std::runtime_error("No playable Roland zones in patch "+r.project.name);r.project.validate(true);return r;}
    LibraryImport all(){Library p;std::set<std::string> warnings;for(const auto& item:patches){auto r=one(item.first);warnings.insert(r.warnings.begin(),r.warnings.end());p.emplace(item.first,std::move(r.project));}return finishLibraryImport(std::move(p),std::move(warnings));}
};
}
