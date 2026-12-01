#pragma once
#include "GigImport.h"
namespace lsfx::instrument {
// Raw 80-track Mirage images, Giebler disk layout and documented wavesample
// parameter offsets. Standard OS sounds only; no analog circuitry emulation.
class MirageReader {
    Bytes disk; std::string base; std::map<Address,std::string> names;
    static constexpr size_t track=5632, large=5120, imageSize=80*track;
    unsigned mask()const{return disk[33*track-1];}
    size_t offset(int half)const{return size_t(2+13*half)*track;}
    bool present(int half)const{return (mask()&(2u<<half))!=0;}
    bool validWave(size_t q)const{return disk[q+9]==1&&disk[q+10]<=7&&disk[q+15]<=60&&disk[q+16]<=disk[q+17]&&disk[q+12]<=63;}
    bool playable(int h)const{if(!present(h))return false;for(int i=0;i<8;++i)if(validWave(offset(h)+24*i))return true;return false;}
    static int timeMs(unsigned x){return x==0?0:int(std::round(5.0*std::pow(2000.0,std::min(31u,x)/31.0)));}
    void addHalf(SourceImport& r,int half,int program,int low,int high){
        if(!present(half)||low>high)return;
        auto p=offset(half);auto pp=p+481+36*program;
        Bytes pcm;pcm.reserve(66560);for(int t=0;t<13;++t)pcm.insert(pcm.end(),disk.begin()+p+t*track,disk.begin()+p+t*track+large);
        std::map<int,std::vector<int>> groups;
        for(int i=0;i<8;++i){auto q=p+i*24;if(validWave(q))groups[disk[q+15]].push_back(i);}
        int cursor=low;
        for(const auto& g:groups){int end=std::min(high,36+g.first);if(end<cursor)continue;
            // Mix Mode uses consecutive wavesamples. Preserve both layers when
            // they share the same top key. Static balance is an approximation.
            std::vector<std::pair<int,double>> layers;
            const int first=g.second.front();
            const auto balance=std::clamp(double(disk[pp+4])/252.0,0.0,1.0);
            if(disk[pp+11]==1 && g.second.size()>1 && first%2==0 && g.second[1]==first+1){
                if(balance<1.0)layers.emplace_back(first,1.0-balance);
                if(balance>0.0)layers.emplace_back(first+1,balance);
            }else layers.emplace_back(first,1.0);
            for(const auto& layer:layers){int i=layer.first;
            auto q=p+24*i;unsigned start=unsigned(disk[q+16])*256,stop=(unsigned(disk[q+17])+1)*256,n=stop-start;
            if(n<2)continue;
            auto w=std::make_shared<Blob>();tag(*w,"RIFF");add32(*w,36+n*2);tag(*w,"WAVE");tag(*w,"fmt ");add32(*w,16);add16(*w,1);add16(*w,1);add32(*w,29411);add32(*w,58822);add16(*w,2);add16(*w,16);tag(*w,"data");add32(*w,n*2);
            for(unsigned k=start;k<stop;++k)add16(*w,uint16_t((int(pcm[1024+k])-128)*256));
            Zone z;z.sample=int(r.project.samples.size());z.low=cursor;z.high=end;z.root=(half%2)?81:52;z.pitch=(int(disk[q+10])-4)*1200+(int(disk[q+11])-128)*5;z.endFrame=int(n)-1;
            auto nm=std::string(half%2?"Upper ":"Lower ")+"Wave "+std::to_string(i+1);r.project.samples.push_back({nm,"wav",w,fingerprint(*w),z.root,int(n)});
            unsigned ls=unsigned(disk[q+18])*256,le=unsigned(disk[q+19])*256+disk[q+20];if(disk[q+21]&&ls>=start&&le<stop&&le>ls){z.loopStart=int(ls-start);z.loopEnd=int(le-start);z.loopMode=1;}
            auto peak=std::min(31u,unsigned(disk[pp+23]));auto sustain=std::min(31u,unsigned(disk[pp+25]));z.ampAttack=timeMs(disk[pp+22]);z.ampDecay=timeMs(disk[pp+24]);z.ampSustain=peak?std::min(100,int(std::round(100.0*sustain/peak))):0;z.ampRelease=timeMs(disk[pp+26]);
            double gain=double(disk[q+12])/63.0*peak/31.0*layer.second;z.level=gain>0?int(std::round(2000*std::log10(gain))) :sf2MinLevel;z.level=std::clamp(z.level,sf2MinLevel,0);fitImportedZone(r,z);r.project.zones.push_back(z);}cursor=end+1;
        }
    }
public:
    static bool matches(const Path& p){std::ifstream f(p,std::ios::binary|std::ios::ate);if(!f||f.tellg()!=imageSize)return false;f.seekg(33*track-1);char c=0;f.get(c);auto m=static_cast<unsigned char>(c);return bool(f)&&(m&0x81)==0&&(m&0x7e)!=0;}
    explicit MirageReader(const Path& path){require(matches(path),"Invalid Mirage image size");std::ifstream f(path,std::ios::binary);disk.resize(imageSize);f.read(reinterpret_cast<char*>(disk.data()),disk.size());require(bool(f),"Truncated Mirage image");auto m=mask();require((m&0x81)==0&&(m&0x7e)!=0,"Invalid Mirage sound directory");for(size_t i=32*track+large;i<33*track;++i)require(disk[i]==m,"Invalid Mirage directory sector");base=asciiName(path.stem().u8string());for(int s=0;s<3;++s){bool any=false;for(int h=2*s;h<2*s+2;++h)if(present(h))for(int i=0;i<8;++i)any|=validWave(offset(h)+24*i);if(any)for(int j=0;j<4;++j)names.emplace(Address{0,s*4+j},base+" Sound "+std::to_string(s+1)+" Program "+std::to_string(j+1));}require(!names.empty(),"No supported Mirage wavesamples");}
    std::map<Address,std::string> catalog()const{return names;}
    SourceImport one(Address a){SourceImport r;r.project.name=names.at(a);r.project.format=Format::sf2;r.warnings.insert("Experimental Mirage: static paired oscillator balance, approximate tuning and amplitude envelope; detune, filters, dynamic mix, velocity modulation and custom OS unsupported");int h=a.second/4*2,j=a.second%4;int split=65;if(playable(h)){int top=-1;for(int i=0;i<8;++i){auto q=offset(h)+24*i;if(validWave(q))top=std::max(top,int(disk[q+15]));}if(top>=0&&top<60)split=36+top;}addHalf(r,h,j,36,playable(h+1)?split:96);addHalf(r,h+1,j,playable(h)?split+1:36,96);require(!r.project.zones.empty(),"No playable Mirage zones");r.project.validate(true);return r;}
    LibraryImport all(){Library p;std::set<std::string> warnings;for(const auto& x:names){auto r=one(x.first);warnings.insert(r.warnings.begin(),r.warnings.end());p.emplace(x.first,std::move(r.project));}return finishLibraryImport(std::move(p),std::move(warnings));}
};
}
