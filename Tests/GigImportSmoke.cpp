#include "../Source/GigImport.h"
#include <iostream>
// Optional real-file smoke test; the copyrighted library is not distributed.
int main(int argc,char** argv){if(argc!=2){std::cerr<<"Usage: LSFXGigImportSmoke file.gig\n";return 2;}try{auto r=lsfx::instrument::importGigLibrary(std::filesystem::u8path(argv[1]));for(const auto& item:r.programs){item.second.validate(true);std::cout<<item.first.first<<":"<<item.first.second<<" "<<item.second.name<<"; "<<item.second.samples.size()<<" samples; "<<item.second.zones.size()<<" zones\n";}for(const auto& w:r.warnings)std::cout<<w<<"\n";return 0;}catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}}
