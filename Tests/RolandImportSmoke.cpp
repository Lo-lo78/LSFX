#include "../Source/AkaiImport.h"
#include <iostream>
// Optional standalone test with user-supplied raw Roland disk images.
int main(int argc,char** argv){
    if(argc<2){std::cerr<<"Usage: RolandImportSmoke file.OUT ...\n";return 2;}
    try{for(int i=1;i<argc;++i){auto path=std::filesystem::u8path(argv[i]);auto catalog=lsfx::instrument::legacyCatalog(path);auto library=lsfx::instrument::importLegacyLibrary(path);if(catalog.size()!=library.programs.size())throw std::runtime_error("Catalog mismatch");for(const auto& item:library.programs){auto single=lsfx::instrument::importLegacyProgram(path,item.first);single.project.validate(true);for(const auto& sample:single.project.samples){auto& b=*sample.bytes;for(size_t n=44;n<b.size();n+=2)if(b[n]&15)throw std::runtime_error("Roland PCM is not aligned to 12 bits");}}std::cout<<argv[i]<<": "<<library.programs.size()<<" patches PASS\n";}return 0;}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
