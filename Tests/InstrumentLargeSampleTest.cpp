#include "../Source/InstrumentSourceImport.h"
#include <iostream>
using namespace lsfx::instrument;
int main(int argc,char** argv){
    if(argc!=2)return 2;
    try{
        auto base=std::filesystem::u8path(argv[1]);std::filesystem::create_directories(base);
        auto sfz=base/"large.sfz";{std::ofstream f(sfz);for(int i=0;i<5;++i)f<<"<region> key="<<60+i<<" sample=large"<<i<<".wav\n";}
        int reads=0;
        auto loaded=importSFZProgram(sfz,[&](const Path& file){
            // Valid PCM16 stereo WAV bytes; simulate the file reader while
            // testing the actual SFZ parser, sample pool and preview staging.
            const size_t pcm=(reads==0?272ull:224ull)*1024*1024;
            auto b=std::make_shared<Blob>();tag(*b,"RIFF");add32(*b,uint32_t(pcm+36));tag(*b,"WAVE");tag(*b,"fmt ");add32(*b,16);add16(*b,1);add16(*b,2);add32(*b,44100);add32(*b,176400);add16(*b,4);add16(*b,16);tag(*b,"data");add32(*b,uint32_t(pcm));b->resize(pcm+44,uint8_t(++reads));
            return ImportedAudio{{file.filename().u8string(),"wav",b,0,60,int(pcm/4)},-1,-1};
        });
        const auto& p=loaded.project;require(reads==5&&p.samples.size()==5&&p.zones.size()==5&&p.bytes()>1024ull*1024*1024,"Large sample import failed");require(p.samples[0].bytes->size()>256ull*1024*1024,"Single sample fixture too small");
        Library programs;storeProgram(programs,p,{0,0},false);auto packed=packLibrary(p,programs);require(packed.pool.samples.size()==5&&packed.pool.bytes()==p.bytes(),"Large library did not share samples");
        auto temp=base/"preview";{SfzPreviewFiles cache(temp);auto def=cache.prepare(p);require(std::filesystem::exists(def),"Large preview definition missing");for(size_t i=0;i<p.samples.size();++i)require(std::filesystem::file_size(temp/"Samples"/sampleFilename(i,p.samples[i]))==p.samples[i].bytes->size(),"Large preview sample truncated");auto modified=p;modified.zones[0].pan=50;cache.prepare(modified);}
        require(!std::filesystem::exists(temp),"Large preview cache not removed");
        std::cout<<"PASS: SFZ import, shared program pool and native preview staging, "<<p.bytes()/1048576<<" MiB, largest sample "<<p.samples[0].bytes->size()/1048576<<" MiB\n";
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
