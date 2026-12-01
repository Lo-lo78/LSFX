#pragma once
#include <JuceHeader.h>
#include "InstrumentProject.h"
#include "InstrumentSourceImport.h"
#include "AkaiImport.h"
namespace lsfx::instrument {
inline juce::String js(const std::string& s) {return juce::String::fromUTF8(s.c_str());}
inline std::string ss(const juce::String& s) {return s.toStdString();}
inline Path pathOf(const juce::File& f) {return std::filesystem::u8path(f.getFullPathName().toRawUTF8());}
inline juce::File fileOf(const Path& p) {return juce::File(js(p.u8string()));}
inline std::shared_ptr<Blob> readBlob(juce::InputStream& in,juce::int64 size,size_t cap,bool exactEntry=true) {
    require(size>0&&uint64_t(size)<=cap,"Invalid or oversized project entry");
    auto b=std::make_shared<Blob>(size_t(size));size_t pos=0;
    while(pos<b->size()) {int n=in.read(b->data()+pos,int(std::min<size_t>(65536,b->size()-pos)));require(n>0,"Truncated sample or project entry");pos+=size_t(n);}
    if(exactEntry){char extra=0;require(in.read(&extra,1)<=0,"Project entry length mismatch");}return b;
}
inline std::unique_ptr<juce::AudioFormatReader> readerFor(juce::AudioFormatManager& formats,const Blob& b) {
    std::unique_ptr<juce::AudioFormatReader> r(formats.createReaderFor(std::make_unique<juce::MemoryInputStream>(b.data(),b.size(),false)));
    require(r&&r->numChannels>=1&&r->numChannels<=2&&r->lengthInSamples>0&&r->lengthInSamples<=((std::numeric_limits<int>::max)()-64)&&r->sampleRate>=400&&r->sampleRate<=384000,"Unsupported or invalid mono/stereo audio sample");return r;
}
inline int inferRoot(const juce::AudioFormatReader& reader,const juce::String& name) {
    auto meta=reader.metadataValues.getValue("MidiUnityNote",{});
    if(meta.isNotEmpty()){auto n=meta.getIntValue();if(n>=0&&n<=127)return n;}
    // Recognise an isolated note in a filename: Piano_C4, Bass-F#2, etc.
    static const std::regex notePattern(R"((^|[ _.-])([A-Ga-g][#b]?-?[0-9])($|[ _.-]))");
    std::smatch m;auto text=ss(name);
    if(std::regex_search(text,m,notePattern)){try{auto n=sfzexport::key(m[2].str());if(n>=0&&n<=127)return n;}catch(...) {}}
    return 60;
}
inline Sample importSample(juce::AudioFormatManager& formats,const juce::File& f,bool externalSFZ=false) {
    if(externalSFZ&&!f.existsAsFile())throw sfzexport::SampleUnavailable("SFZ sample not found");
    auto ext=ss(f.getFileExtension().substring(1).toLowerCase());if(externalSFZ&&!extensionOK(ext))throw sfzexport::SampleUnavailable("Unsupported SFZ sample file format");require(extensionOK(ext),"Only WAV, AIFF and FLAC samples are supported");
    auto stream=f.createInputStream();if(externalSFZ&&!stream)throw sfzexport::SampleUnavailable("Cannot open SFZ sample");require(bool(stream),"Cannot open sample");if(externalSFZ&&f.getSize()<=0)throw sfzexport::SampleUnavailable("Empty SFZ sample file");require(f.getSize()>0&&uint64_t(f.getSize())<=maxSampleBytes,"Sample file exceeds supported single-file size");std::shared_ptr<Blob> b;try{b=readBlob(*stream,f.getSize(),maxSampleBytes);}catch(const std::runtime_error&){if(externalSFZ)throw sfzexport::SampleUnavailable("Cannot read SFZ sample");throw;}
    std::unique_ptr<juce::AudioFormatReader> reader;
    if(externalSFZ){reader.reset(formats.createReaderFor(std::make_unique<juce::MemoryInputStream>(b->data(),b->size(),false)));if(!reader||reader->numChannels<1||reader->numChannels>2||reader->lengthInSamples<=0||reader->sampleRate<400||reader->sampleRate>384000)throw sfzexport::SampleUnavailable("Cannot decode SFZ sample or unsupported audio format");require(reader->lengthInSamples<=((std::numeric_limits<int>::max)()-64),"SFZ sample exceeds supported frame limit");}else reader=readerFor(formats,*b);return {ss(f.getFileName()),ext,b,fingerprint(*b),inferRoot(*reader,f.getFileNameWithoutExtension()),int(reader->lengthInSamples)};
}
inline SourceImport importLoadedSource(const juce::File& file,int bank,int program) {
    if(file.hasFileExtension("td0;img;akai;ima;dsk;raw;flp;fdd;disk;bin;dd;hd;out;edm"))return importLegacyProgram(pathOf(file),{bank,program});
    if(file.hasFileExtension("gig"))return GigReader(pathOf(file)).one({bank,program});
    if(file.hasFileExtension("sf2"))return importSF2Program(pathOf(file),bank,program);
    require(file.hasFileExtension("sfz"),"Unsupported instrument source");
    juce::AudioFormatManager formats;formats.registerBasicFormats();
    return importSFZProgram(pathOf(file),[&](const Path& path){ImportedAudio a;a.sample=importSample(formats,fileOf(path),true);auto reader=readerFor(formats,*a.sample.bytes);const auto& m=reader->metadataValues;
        if(m.getValue("NumSampleLoops","0").getIntValue()>0){auto start=m.getValue("Loop0Start","-1").getLargeIntValue(),end=m.getValue("Loop0End","-1").getLargeIntValue();if(start>=0&&end>=start&&end<a.sample.frames){a.loopStart=int(start);a.loopEnd=int(end);}}
        return a;});
}
inline LibraryImport importSourceLibrary(const juce::File& file){
    if(file.hasFileExtension("gig;td0;img;akai;ima;dsk;raw;flp;fdd;disk;bin;dd;hd;out;edm"))return importLegacyLibrary(pathOf(file));
    if(file.hasFileExtension("sf2"))return importSF2Library(pathOf(file));
    auto imported=importLoadedSource(file,0,0);Library programs;programs.emplace(Address{0,0},std::move(imported.project));return finishLibraryImport(std::move(programs),std::move(imported.warnings));
}
inline sfzexport::Audio decode(juce::AudioFormatManager& formats,const Sample& s) {
    auto r=readerFor(formats,*s.bytes);sfzexport::Audio a;a.rate=int(r->sampleRate);a.channels=int(r->numChannels);a.root=s.root;a.sourceBytes=s.bytes->size();a.sourceBits=int(r->bitsPerSample);
    a.pcm.resize(size_t(r->lengthInSamples)*size_t(a.channels));juce::AudioBuffer<float> block(a.channels,32768);
    for(juce::int64 pos=0;pos<r->lengthInSamples;) {int n=int(std::min<juce::int64>(32768,r->lengthInSamples-pos));require(r->read(&block,0,n,pos,true,a.channels==2),"Cannot decode sample");for(int i=0;i<n;++i)for(int ch=0;ch<a.channels;++ch)a.pcm[size_t(pos+i)*a.channels+ch]=block.getSample(ch,i);pos+=n;}
    return a;
}
inline void installNew(const juce::File& temporary,const juce::File& target) {
    require(!target.exists(),"Destination already exists; choose a new name");
    // On Windows rename fails if the destination already exists. On other
    // platforms the explicit existence check is still used.
    std::filesystem::rename(pathOf(temporary),pathOf(target));
}
inline void writeProgramXml(juce::XmlElement& parent,const Project& p,const std::vector<int>& refs){
    parent.setAttribute("name",js(p.name));parent.setAttribute("format",p.format==Format::sf2?"sf2":"sfz");auto* resources=parent.createNewChildElement("Refs");auto* zones=parent.createNewChildElement("Zones");
    for(size_t i=0;i<p.samples.size();++i){auto* n=resources->createNewChildElement("Ref");n->setAttribute("id",refs.at(i));n->setAttribute("name",js(p.samples[i].name));n->setAttribute("root",p.samples[i].root);}
    for(const auto& z:p.zones){auto* n=zones->createNewChildElement("Zone");for(const auto& param:zoneParams)n->setAttribute(param.key,z.*param.member);for(const auto& g:z.nativeGenerators){auto* e=n->createNewChildElement("NativeGen");e->setAttribute("id",g.id);e->setAttribute("value",g.value);e->setAttribute("baseline",g.baseline);}for(const auto& m:z.mods){auto* e=n->createNewChildElement("Mod");e->setAttribute("source",m.source);e->setAttribute("dest",m.destination);e->setAttribute("amount",m.amount);e->setAttribute("secondary",m.secondary);e->setAttribute("transform",m.transform);e->setAttribute("sfz",int(m.sfz));}}
}
inline void saveProject(const Project& p,const juce::File& target,bool replaceKnownProject=false,const Library& programs={},bool forceSequential=false,std::optional<Address> activeAddress={},const std::atomic<bool>* cancel=nullptr) {
    sf2export::checkCancel(cancel);const auto packed=packLibrary(p,programs);const auto& pool=packed.pool;require(target.hasFileExtension("lsfx-instrument"),"Invalid project extension");
    require(!target.exists()||(replaceKnownProject&&target.existsAsFile()),"Project exists; choose a new name");
    juce::XmlElement xml("LSFXInstrument");xml.setAttribute("version",5);xml.setAttribute("name",js(p.name));xml.setAttribute("format",p.format==Format::sf2?"sf2":"sfz");
    if(activeAddress){xml.setAttribute("activeBank",activeAddress->first);xml.setAttribute("activeProgram",activeAddress->second);}
    auto* samples=xml.createNewChildElement("Samples");
    for(const auto& s:pool.samples){auto* node=samples->createNewChildElement("Sample");node->setAttribute("name",js(s.name));node->setAttribute("extension",js(s.extension));node->setAttribute("root",s.root);node->setAttribute("bytes",juce::String(juce::int64(s.bytes->size())));node->setAttribute("hash",js(hashText(s.hash)));}
    writeProgramXml(*xml.createNewChildElement("Draft"),p,packed.refs[0]);auto* table=xml.createNewChildElement("Programs");size_t i=1;
    for(const auto& item:programs){auto* n=table->createNewChildElement("Program");n->setAttribute("bank",item.first.first);n->setAttribute("program",item.first.second);writeProgramXml(*n,item.second,packed.refs.at(i++));}
    const auto text=xml.toString();require(text.getNumBytesAsUTF8()<=512*1024*1024,"Project manifest too large");
    juce::TemporaryFile temp(target);
    // JUCE's classic ZIP writer has 32-bit offsets. Keep ordinary projects
    // compatible and switch to a lossless sequential container well before 4 GiB.
    if(forceSequential||pool.samples.size()>=60000||pool.bytes()>3ull*1024*1024*1024){
        std::ofstream out(pathOf(temp.getFile()),std::ios::binary|std::ios::trunc);require(bool(out),"Cannot create large project file");
        writeRawProject(out,std::string(text.toRawUTF8(),size_t(text.getNumBytesAsUTF8())),pool);
        out.close();require(bool(out),"Cannot write large instrument project");
    }else{
    juce::ZipFile::Builder zip;
    zip.addEntry(new juce::MemoryInputStream(text.toRawUTF8(),size_t(text.getNumBytesAsUTF8()),true),6,"project.xml",juce::Time::getCurrentTime());
    for(size_t i=0;i<pool.samples.size();++i){const auto& s=pool.samples[i];zip.addEntry(new juce::MemoryInputStream(s.bytes->data(),s.bytes->size(),false),s.extension=="flac"?0:6,"Samples/"+js(sampleFilename(i,s)),juce::Time::getCurrentTime());}
    {auto out=temp.getFile().createOutputStream();require(out&&out->openedOk(),"Cannot create project file");require(zip.writeToStream(*out,nullptr),"Cannot compress instrument project");out->flush();require(out->getStatus().wasOk(),"Cannot write instrument project");}
    }
    sf2export::checkCancel(cancel);
    if(replaceKnownProject) require(temp.overwriteTargetFileWithTemporary(),"Cannot replace project");else installNew(temp.getFile(),target);
}
inline int intAttr(const juce::XmlElement& e,const char* key) {
    require(e.hasAttribute(key),"Missing project attribute");auto s=ss(e.getStringAttribute(key));size_t count=0;int n=std::stoi(s,&count);require(count==s.size(),"Invalid project number");return n;
}
inline std::shared_ptr<Blob> entry(juce::ZipFile& zip,const juce::String& name,size_t cap) {
    const auto* e=zip.getEntry(name);require(e&&!e->isSymbolicLink,"Missing or invalid project entry");std::unique_ptr<juce::InputStream> in(zip.createStreamForEntry(*e));require(bool(in),"Cannot open project entry");return readBlob(*in,e->uncompressedSize,cap);
}
inline void readZones(Project& p,const juce::XmlElement* zones,int version){
    require(zones&&zones->getNumChildElements()<=int(maxZones),"Invalid zone table");
    for(auto* n=zones->getFirstChildElement();n;n=n->getNextElement()){require(n->hasTagName("Zone"),"Invalid zone record");Zone z;for(size_t i=0;i<std::size(zoneParams);++i){const auto& param=zoneParams[i];if(n->hasAttribute(param.key))z.*param.member=intAttr(*n,param.key);else if(i==0||i==1||i==2||i==3||i==4||i==5||i==6||i==7||i==8)throw std::runtime_error("Missing core zone parameter");}if(version<4){require(z.level>=-60&&z.level<=0,"Invalid legacy zone level");z.level=legacyLevel(z.level,p.format);}for(auto* e=n->getFirstChildElement();e;e=e->getNextElement()){if(version>=4&&e->hasTagName("NativeGen")){require(z.nativeGenerators.size()<maxNativeGenerators,"Too many exact SF2 generators");z.nativeGenerators.push_back({intAttr(*e,"id"),intAttr(*e,"value"),intAttr(*e,"baseline")});continue;}require(e->hasTagName("Mod")&&z.mods.size()<maxZoneMods,"Invalid modulator record");int fmt=intAttr(*e,"sfz");require(fmt==0||fmt==1,"Invalid modulation format");z.mods.push_back({intAttr(*e,"source"),intAttr(*e,"dest"),intAttr(*e,"amount"),intAttr(*e,"secondary"),intAttr(*e,"transform"),fmt!=0});}p.zones.push_back(z);}
}
inline Project readProgramXml(const juce::XmlElement& node,const Project& pool,int version){
    Project p;p.format=pool.format;if(version>=5){auto f=node.getStringAttribute("format");require(f=="sf2"||f=="sfz","Invalid program format");p.format=f=="sf2"?Format::sf2:Format::sfz;}p.name=ss(node.getStringAttribute("name"));auto* refs=node.getChildByName("Refs");require(refs&&refs->getNumChildElements()<=int(maxSamples),"Invalid program sample references");
    for(auto* n=refs->getFirstChildElement();n;n=n->getNextElement()){int id=intAttr(*n,"id");require(n->hasTagName("Ref")&&id>=0&&size_t(id)<pool.samples.size(),"Invalid shared sample reference");auto sample=pool.samples[size_t(id)];sample.name=ss(n->getStringAttribute("name"));sample.root=intAttr(*n,"root");p.samples.push_back(std::move(sample));}
    readZones(p,node.getChildByName("Zones"),version);p.validate();return p;
}
struct ProjectBundle {Project draft;Library programs;std::optional<Address> activeAddress;};
inline ProjectBundle openLibraryProject(const juce::File& f) {
    require(f.hasFileExtension("lsfx-instrument")&&f.existsAsFile(),"Invalid instrument project file");
    auto raw=f.createInputStream();require(bool(raw),"Cannot open instrument project");char signature[8]{};
    bool sequential=raw->read(signature,8)==8&&std::memcmp(signature,rawProjectMagic,8)==0;
    std::unique_ptr<juce::ZipFile> zip;std::shared_ptr<Blob> manifest;
    if(sequential){char length[8]{};require(raw->read(length,8)==8,"Truncated large project header");uint64_t n=0;for(int i=0;i<8;++i)n|=uint64_t(uint8_t(length[i]))<<(8*i);
        require(n>0&&n<=512ull*1024*1024&&n<=uint64_t(raw->getTotalLength()-raw->getPosition()),"Invalid large project manifest");manifest=readBlob(*raw,juce::int64(n),512*1024*1024,false);
    }else{raw.reset();zip=std::make_unique<juce::ZipFile>(f);require(zip->getNumEntries()>0&&zip->getNumEntries()<=int(maxSamples+1),"Invalid project archive");
        std::set<std::string> entries;for(int i=0;i<zip->getNumEntries();++i){auto* e=zip->getEntry(i);require(e&&!e->isSymbolicLink&&entries.insert(ss(e->filename)).second,"Duplicate or invalid project archive entry");}
        manifest=entry(*zip,"project.xml",512*1024*1024);
    }
    auto xml=juce::parseXML(juce::String::fromUTF8(reinterpret_cast<const char*>(manifest->data()),int(manifest->size())));
    require(xml&&xml->hasTagName("LSFXInstrument")&&(intAttr(*xml,"version")==1||intAttr(*xml,"version")==2||intAttr(*xml,"version")==3||intAttr(*xml,"version")==4||intAttr(*xml,"version")==5),"Unsupported instrument project version");Project p;p.name=ss(xml->getStringAttribute("name"));auto format=xml->getStringAttribute("format");require(format=="sf2"||format=="sfz","Invalid instrument format");p.format=format=="sf2"?Format::sf2:Format::sfz;
    auto* samples=xml->getChildByName("Samples");require(samples&&samples->getNumChildElements()<=int(maxSamples)&&(!zip||zip->getNumEntries()==samples->getNumChildElements()+1),"Invalid project tables");
    juce::AudioFormatManager formats;formats.registerBasicFormats();
    for(auto* n=samples->getFirstChildElement();n;n=n->getNextElement()) {
        require(n->hasTagName("Sample"),"Invalid sample record");Sample s;s.name=ss(n->getStringAttribute("name"));s.extension=ss(n->getStringAttribute("extension"));s.root=intAttr(*n,"root");auto size=intAttr(*n,"bytes");require(extensionOK(s.extension)&&size>0&&size_t(size)<=maxSampleBytes,"Project sample size limit exceeded");
        if(sequential){require(juce::int64(size)<=raw->getTotalLength()-raw->getPosition(),"Truncated large project sample");s.bytes=readBlob(*raw,size,size_t(size),false);}else s.bytes=entry(*zip,"Samples/"+js(sampleFilename(p.samples.size(),s)),size_t(size));require(s.bytes->size()==size_t(size),"Project sample length mismatch");s.hash=fingerprint(*s.bytes);require(js(hashText(s.hash))==n->getStringAttribute("hash"),"Project sample integrity check failed");s.frames=int(readerFor(formats,*s.bytes)->lengthInSamples);p.samples.push_back(std::move(s));
    }
    if(sequential)require(raw->getPosition()==raw->getTotalLength(),"Large project entry length mismatch");
    if(intAttr(*xml,"version")<3){readZones(p,xml->getChildByName("Zones"),intAttr(*xml,"version"));p.validate();return {std::move(p),{}};}
    auto* work=xml->getChildByName("Draft");auto* table=xml->getChildByName("Programs");require(work&&table&&table->getNumChildElements()<=16512,"Invalid project library");ProjectBundle out;if(xml->hasAttribute("activeBank")&&xml->hasAttribute("activeProgram")){int b=intAttr(*xml,"activeBank"),n=intAttr(*xml,"activeProgram");require(b>=0&&b<=128&&n>=0&&n<=127,"Invalid active program address");out.activeAddress=Address{b,n};}out.draft=readProgramXml(*work,p,intAttr(*xml,"version"));size_t zones=0;
    for(auto* n=table->getFirstChildElement();n;n=n->getNextElement()){require(n->hasTagName("Program"),"Invalid program record");int bank=intAttr(*n,"bank"),program=intAttr(*n,"program");require(bank>=0&&bank<=128&&program>=0&&program<=127,"Invalid program address");auto q=readProgramXml(*n,p,intAttr(*xml,"version"));require(!q.zones.empty()&&q.zones.size()<=maxLibraryZones-zones,"Invalid library zone count");zones+=q.zones.size();require(out.programs.emplace(Address{bank,program},std::move(q)).second,"Duplicate program address");}
    packLibrary(out.draft,out.programs);return out;
}
inline Project openProject(const juce::File& f){return openLibraryProject(f).draft;}
inline Library playableProject(ProjectBundle bundle){
    if(bundle.programs.empty()&&!bundle.draft.zones.empty())bundle.programs.emplace(bundle.activeAddress.value_or(Address{0,0}),compactProgram(bundle.draft));
    require(!bundle.programs.empty(),"Instrument project has no playable programs");return std::move(bundle.programs);
}
// Disk mirror for native sfizz playback. Files are private and shared by every
// program referencing the same immutable sample; originals never change.
class ProjectSfzFiles {
    Path directory;
public:
    std::map<Address,Path> definitions;
    ProjectSfzFiles(const Library& programs){
        directory=pathOf(juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("LSFX-Project-"+juce::Uuid().toString()));
        require(std::filesystem::create_directory(directory),"Cannot create project playback directory");
        try{require(std::filesystem::create_directory(directory/"Samples"),"Cannot create project sample directory");std::map<const Blob*,std::string> files;
            for(const auto& item:programs)if(item.second.format==Format::sfz){const auto& p=item.second;std::vector<std::string> names(p.samples.size());for(const auto& z:p.zones){auto i=size_t(z.sample);if(!names[i].empty())continue;const auto& sample=p.samples[i];auto it=files.find(sample.bytes.get());if(it==files.end()){auto name="Samples/"+sampleFilename(files.size(),sample);writeNew(directory/std::filesystem::u8path(name),sample.bytes->data(),sample.bytes->size());it=files.emplace(sample.bytes.get(),std::move(name)).first;}names[i]=it->second;}auto path=directory/(std::to_string(item.first.first)+"_"+std::to_string(item.first.second)+".sfz");auto text=sfzText(p,&names);writeNew(path,text.data(),text.size());definitions.emplace(item.first,path);}
        }catch(...){std::error_code ec;std::filesystem::remove_all(directory,ec);throw;}
    }
    ~ProjectSfzFiles(){std::error_code ec;std::filesystem::remove_all(directory,ec);}
    ProjectSfzFiles(const ProjectSfzFiles&)=delete;ProjectSfzFiles& operator=(const ProjectSfzFiles&)=delete;
};
inline SourceImport importProjectProgram(const juce::File& file,int bank,int program){auto library=playableProject(openLibraryProject(file));auto it=library.find({bank,program});require(it!=library.end(),"Project program no longer exists");SourceImport result;result.project=std::move(it->second);return result;}

// Snapshot the resolved map, not the base font or temporary playback paths.
// A source address may be mapped more than once at different destinations.
class MappedSourceReader {
    struct Font { sf2export::Source source; SF2ImportCache cache; explicit Font(const Path& p):source(p){} };
    std::map<Path,std::unique_ptr<Font>> fonts;
    std::map<Path,Library> projects;
    std::map<Path,std::unique_ptr<GigReader>> gigs;
    std::map<std::tuple<Path,int,int>,SourceImport> imported;
public:
    SourceImport read(const sf2export::Entry& e) {
        auto file=fileOf(e.path); const bool sfz=file.hasFileExtension("sfz");
        auto key=std::make_tuple(e.path,sfz?0:e.sourceBank,sfz?0:e.sourceProgram);
        if(auto it=imported.find(key);it!=imported.end())return it->second;
        SourceImport result;
        if(file.hasFileExtension("sf2")) {
            auto& font=fonts[e.path];if(!font)font=std::make_unique<Font>(e.path);
            result=importSF2Program(font->source,e.sourceBank,e.sourceProgram,font->cache);
        }else if(file.hasFileExtension("gig")){
            auto& gig=gigs[e.path];if(!gig)gig=std::make_unique<GigReader>(e.path);result=gig->one({e.sourceBank,e.sourceProgram});
        }else if(file.hasFileExtension("lsfx-instrument")){
            auto it=projects.find(e.path);if(it==projects.end())it=projects.emplace(e.path,playableProject(openLibraryProject(file))).first;
            auto slot=it->second.find({e.sourceBank,e.sourceProgram});require(slot!=it->second.end(),"Project program no longer exists");result.project=slot->second;
        }else result=importLoadedSource(file,e.sourceBank,e.sourceProgram);
        imported.emplace(std::move(key),result);return result;
    }
};
inline LibraryImport importMappedLibrary(const std::vector<sf2export::Entry>& entries,std::optional<Address> preferred={},const std::atomic<bool>* cancel=nullptr,std::atomic<int>* progress=nullptr) {
    MappedSourceReader reader;return importMappedPrograms(entries,[&](const sf2export::Entry& e){return reader.read(e);},preferred,cancel,progress);
}
inline juce::File exportInstrument(const Project& p,const juce::File& target,const std::atomic<bool>* cancel=nullptr) {
    p.validate(true);require(!target.exists(),"Destination exists; choose a new name");
    if(target.hasFileExtension("sfz")){return fileOf(exportSFZ(p,pathOf(target.getParentDirectory().getChildFile(target.getFileNameWithoutExtension())),cancel));}
    require(target.hasFileExtension("sf2"),"Invalid SF2 destination");juce::TemporaryFile temp(target);
    juce::AudioFormatManager formats;formats.registerBasicFormats();std::map<Path,size_t> indices;for(size_t i=0;i<p.samples.size();++i)indices.emplace(std::filesystem::u8path(sampleFilename(i,p.samples[i])),i);
    sfzexport::Report report;sfzexport::convertRegions(regions(p),p.name,pathOf(temp.getFile()),[&](const Path& key){auto it=indices.find(key);require(it!=indices.end(),"Invalid editor sample reference");return decode(formats,p.samples[it->second]);},report);
    require(report.regions==p.zones.size()&&report.skipped==0,"Instrument export lost zones");
    // Read the generated tables before installing the file.
    {sf2export::Source verified(pathOf(temp.getFile()));require(verified.presets.count({0,0})==1,"Generated SoundFont missing program 0");}
    installNew(temp.getFile(),target);return target;
}
inline juce::File exportLibrary(const Project& work,const Library& library,const juce::File& target,bool replaceConfirmedSF2=false,sfzexport::Report* report=nullptr,bool highResolution=true,const std::atomic<bool>* cancel=nullptr){
    require(!library.empty(),"Save at least one program in F6 before exporting");
    require(!target.exists()||(target.hasFileExtension("sf2")&&replaceConfirmedSF2&&target.existsAsFile()),"Destination exists; choose a new name");
    if(target.hasFileExtension("sfz")){return fileOf(exportSFZLibrary(work,library,pathOf(target.getParentDirectory().getChildFile(target.getFileNameWithoutExtension()))));}
    require(target.hasFileExtension("sf2"),"Invalid SF2 destination");juce::TemporaryFile temp(target);juce::AudioFormatManager formats;formats.registerBasicFormats();
    {std::fstream out(pathOf(temp.getFile()),std::ios::binary|std::ios::out|std::ios::trunc);require(bool(out),"Cannot open export file");Project label;label.format=Format::sf2;label.name=ss(target.getFileNameWithoutExtension());if(label.name.empty()||label.name.size()>256)label.name="LSFX library";writeSF2Library(label,library,out,[&](const Sample& sample){return decode(formats,sample);},report,highResolution,cancel);}
    {sf2export::Source verified(pathOf(temp.getFile()));require(verified.presets.size()==library.size(),"Export lost programs");for(const auto& item:library)require(verified.presets.count(item.first)==1,"Export lost a program address");}
    // The native save dialog already confirmed the exact SF2 path. Only
    // replace after the complete temporary SoundFont has been validated.
    sf2export::checkCancel(cancel);
    if(replaceConfirmedSF2)require(temp.overwriteTargetFileWithTemporary(),"Cannot replace SoundFont destination");
    else installNew(temp.getFile(),target);
    return target;
}

inline juce::String projectLibraryInfo(const Project& draft,const Library& programs){
    const auto packed=packLibrary(draft,programs);uint64_t frames=0,zones=0,mods=0;std::set<int> banks;size_t sf2=0,sfz=0;juce::AudioFormatManager formats;formats.registerBasicFormats();
    for(const auto& s:packed.pool.samples){auto r=readerFor(formats,*s.bytes);frames+=uint64_t(r->lengthInSamples)*r->numChannels;}
    for(const auto& item:programs){banks.insert(item.first.first);item.second.format==Format::sf2?++sf2:++sfz;zones+=item.second.zones.size();for(const auto& z:item.second.zones)mods+=z.mods.size();}
    return "Library information. Occupied banks: "+juce::String(int(banks.size()))+". Stored programs: "+juce::String(int(programs.size()))+" (SF2 "+juce::String(int(sf2))+", SFZ "+juce::String(int(sfz))+"). Stored zones: "+juce::String(juce::int64(zones))+". Explicit modulators: "+juce::String(juce::int64(mods))+". Unique audio resources including draft: "+juce::String(juce::int64(packed.pool.samples.size()))+". Encoded audio bytes: "+juce::String(juce::int64(packed.pool.bytes()))+". Full unique decoded channel frames: "+juce::String(juce::int64(frames))+". Raw PCM estimates before slicing, sharing and metadata: 16 bit "+juce::String(juce::int64(frames*2))+" bytes; 24 bit "+juce::String(juce::int64(frames*3))+" bytes. Export size and table usage depend on conversion and are measured during export.";
}
struct SplitOutput {juce::File directory;juce::File map;size_t parts=0;uint64_t bytes=0;};
template<class Writer> SplitOutput exportSplit(const juce::File& target,const std::vector<Address>& addresses,Writer writer,const std::atomic<bool>* cancel=nullptr){
    require(!addresses.empty(),"No playable programs to export");auto destination=target.getSiblingFile(target.getFileNameWithoutExtension()+"_Parts");require(!destination.exists(),"Split destination folder already exists; choose a different export name");
    auto staging=destination.getSiblingFile("LSFX-export-"+juce::Uuid().toString());auto dir=pathOf(staging);require(std::filesystem::create_directory(dir),"Cannot create split staging folder");
    try{std::vector<sf2export::SplitPart> parts;sf2export::splitRanges(addresses,0,addresses.size(),dir,parts,writer,cancel);sf2export::checkCancel(cancel);
        juce::XmlElement xml("LSoundFontState");xml.setAttribute("version",14);xml.setAttribute("relativeSources",true);xml.setAttribute("file",js(parts.front().path.filename().u8string()));xml.setAttribute("ch1",addresses.front().first*128+addresses.front().second);xml.setAttribute("ch10",128*128);
        uint64_t bytes=0;for(size_t i=0;i<parts.size();++i){bytes+=std::filesystem::file_size(parts[i].path);if(i==0)continue;for(const auto& a:parts[i].addresses){auto* e=xml.createNewChildElement("MapEdit");e->setAttribute("bank",a.first);e->setAttribute("program",a.second);e->setAttribute("sourceBank",a.first);e->setAttribute("sourceProgram",a.second);e->setAttribute("path",js(parts[i].path.filename().u8string()));}}
        auto name=target.getFileNameWithoutExtension()+".lsfx";auto f=staging.getChildFile(name);require(f.replaceWithText(xml.toString()),"Cannot write split library preset");sf2export::checkCancel(cancel);installNew(staging,destination);return {destination,destination.getChildFile(name),parts.size(),bytes};
    }catch(...){std::error_code ec;std::filesystem::remove_all(dir,ec);throw;}
}
inline SplitOutput exportSplitLibrary(const Project& work,const Library& programs,const juce::File& target,bool highResolution,sfzexport::Report* report=nullptr,const std::atomic<bool>* cancel=nullptr){
    std::vector<Address> addresses;for(const auto& item:programs)addresses.push_back(item.first);juce::AudioFormatManager formats;formats.registerBasicFormats();sfzexport::Report total;total.bits=highResolution?24:16;
    auto result=exportSplit(target,addresses,[&](size_t first,size_t last,const Path& path){Library subset;for(size_t i=first;i<last;++i)subset.emplace(addresses[i],programs.at(addresses[i]));sfzexport::Report current;std::fstream out(path,std::ios::binary|std::ios::out|std::ios::trunc);require(bool(out),"Cannot open split part");writeSF2Library(work,subset,out,[&](const Sample& sample){return decode(formats,sample);},&current,highResolution,cancel);out.close();require(bool(out),"Cannot close split part");total.regions+=current.regions;total.skipped+=current.skipped;total.warnings.insert(current.warnings.begin(),current.warnings.end());},cancel);if(report)*report=std::move(total);return result;
}
struct EditorPosition {int page=0,sample=0,zone=0,parameter=0,mode=0,start=60,step=0,focus=10,modSource=129,modRow=0,modColumn=0,bank=0,program=0;};
struct Draft {Project project;Library programs;juce::File savedFile;bool dirty=false;EditorPosition position;std::vector<Project> undo,redo;std::optional<Zone> clipboard;std::optional<Address> activeProgram;};
// Reset editor memory only. Retain the selected source format, but detach
// from the previous archive so the next quick save asks for a filename.
inline void startNewProject(Draft& draft) {
    const auto format=draft.project.format;
    draft=Draft{};
    draft.project.format=format;
}
}
