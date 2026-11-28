// Standalone structural tests. CI additionally loads/renders the generated SF2
// using the actual linked FluidSynth (separate process).
#include "../Source/SoundFontExport.h"
#include <iostream>
using namespace lsfx::sf2export;
int main(int argc,char** argv) {
    if(argc!=4)return 2;
    try {
        Path a=argv[1],b=argv[2],out=argv[3];
        std::vector<Entry> map{{a,0,0,0,0},{a,0,0,3,7},{b,128,0,128,0}};
        auto r=exportFile(map,out);
        require(r.presets==3&&r.sources==2&&r.instruments==2&&r.samples==2,"Dependency reuse or source selection failed");
        Source result(out);require(result.presets.size()==3&&result.presets.count({0,0})&&result.presets.count({3,7})&&result.presets.count({128,0}),"Wrong destination map");
        require(!result.presets.count({0,1}),"Unexpected program");
        std::set<std::string> labels{"sfz"};auto first=allocateSourceLabel(Path("FluidR3 GM.sf2"),labels);auto second=allocateSourceLabel(Path("FluidR3 GS.sf2"),labels);
        require(first=="FluidR3"&&second!=first&&second.size()<=8,"Source label collision");
        require(taggedPresetName(record(38,"Classic machines 01"),"FluidR3")=="Classic machines 01"&&compactPresetName("Very long grand piano")=="Very long gra~piano","Source suffix truncated or long name invalid");
        require(taggedPresetName(record(38,"Piano"),"SFZ")=="Piano SFZ","SFZ suffix missing");
        std::set<std::string> names;std::set<Path> paths{a,b};std::map<Path,std::string> expected;labels={"sfz"};for(const auto& p:paths)expected.emplace(p,allocateSourceLabel(p,labels));
        for(const auto& e:map) {Source src(e.path);auto original=slice(src.ph,src.presets.at({e.sourceBank,e.sourceProgram})*38,38);auto name=uniquePresetName(taggedPresetName(original,expected.at(e.path)),e.bank,e.program,names);auto dest=result.presets.at({e.bank,e.program})*38;require(slice(result.ph,dest,20)==slice(record(38,name.c_str()),0,20),"Wrong exported preset provenance");}

        require(result.ih.size()/22==3&&result.sh.size()/46==3,"Wrong terminal records");
        require(std::filesystem::file_size(out)==r.bytes,"Wrong RIFF size");
        Source original(a);auto n=u32(original.sh,24)-u32(original.sh,20);auto start=u32(result.sh,20);
        require(result.read(result.pcm.pos+2*start,2*n)==original.read(original.pcm.pos+2*u32(original.sh,20),2*n),"PCM changed");
        auto reject=[&](std::vector<Entry> bad,const std::atomic<bool>* c=nullptr) {
            auto failed=out;failed+=".rejected";std::filesystem::remove(failed);bool rejected=false;
            try{exportFile(std::move(bad),failed,c);}catch(const std::exception&){rejected=true;}
            require(rejected&&!std::filesystem::exists(failed),"Invalid map created a file");
        };
        reject({});reject({{a,0,0,129,0}});reject({{a,0,99,0,0}});reject({{a,0,0,0,0},{b,0,0,0,0}});
        std::atomic<bool> cancelled{true};reject(map,&cancelled);
        auto splitDir=out.parent_path()/"split-regression";std::filesystem::remove_all(splitDir);std::filesystem::create_directories(splitDir);
        std::vector<std::pair<int,int>> addresses{{0,0},{3,7},{128,0}};std::vector<SplitPart> parts;
        auto writer=[&](size_t lo,size_t hi,const Path& path){if(hi-lo>1)throw std::runtime_error("SF2 16-bit table index limit exceeded");exportFile(std::vector<Entry>(map.begin()+lo,map.begin()+hi),path);};
        splitRanges(addresses,0,addresses.size(),splitDir,parts,writer);require(parts.size()==3,"Split did not preserve all parts");for(size_t i=0;i<parts.size();++i){Source part(parts[i].path);require(part.presets.count(addresses[i])==1,"Split changed address");}
        bool singleRejected=false;auto failWriter=[](size_t,size_t,const Path&){throw std::runtime_error("SF2 RIFF size limit exceeded");};try{std::vector<SplitPart> none;splitRanges(addresses,0,1,splitDir,none,failWriter);}catch(const std::exception& e){singleRejected=std::string(e.what()).find("alone exceeds")!=std::string::npos;}require(singleRejected,"Unsplittable program not diagnosed");std::filesystem::remove_all(splitDir);
        std::cout<<"PASS: capacity-driven split and original program addresses\n";
        std::cout<<"PASS: selective SF2 export, remapping, shared dependencies, exact PCM, invalid map and cancellation guards\n";
    } catch(const std::exception& e){std::cerr<<"FAIL: "<<e.what()<<'\n';return 1;}
}
