#include "../Source/InstrumentSourceImport.h"
#include <iostream>
using namespace lsfx::instrument;
int main(int argc,char** argv) {
    if(argc!=2)return 2;
    try {
        auto base=std::filesystem::u8path(argv[1]);std::filesystem::create_directories(base);
        Project p;p.name="Editor test";auto a=std::make_shared<Blob>(1024,23);auto b=std::make_shared<Blob>(1024,42);
        int x=p.addSample({"Piano_C3.wav","wav",a,0,48}),y=p.addSample({"Piano_C5.wav","wav",b,0,72});
        int duplicate=p.addSample({"Copy.wav","wav",std::make_shared<Blob>(*a),0,48});require(x==0&&y==1&&duplicate==0&&p.bytes()==2048,"Shared sample deduplication failed");
        p.addZones({y,x},Mapping::multisample);require(p.zones[0].low==0&&p.zones[0].high==60&&p.zones[1].low==61&&p.zones[1].high==127,"Multisample range coverage failed");
        p.addZones({x,y},Mapping::velocity);require(p.zones[2].lowVel==1&&p.zones[2].highVel==63&&p.zones[3].lowVel==64&&p.zones[3].highVel==127,"Velocity range failed");
        p.addZones({x,y},Mapping::chromatic,36);require(p.zones[4].low==36&&p.zones[4].high==36&&p.zones[5].root==37,"Chromatic mapping failed");
        p.addZones({x},Mapping::layer);require(p.zones.back().low==0&&p.zones.back().high==127,"Layer mapping failed");
        require(!p.removeSample(0),"Used sample removed");auto snapshot=p;require(snapshot.samples[0].bytes==p.samples[0].bytes,"Snapshot copied PCM");p.validate(true);
        auto sfz=exportSFZ(p,base/"sfz-test");require(std::filesystem::exists(sfz)&&std::filesystem::file_size(sfz.parent_path()/"Samples"/sampleFilename(0,p.samples[0]))==a->size(),"SFZ package incomplete");
        auto before=std::filesystem::file_size(sfz);bool rejected=false;try{exportSFZ(p,base/"sfz-test");}catch(...){rejected=true;}require(rejected&&std::filesystem::file_size(sfz)==before,"Overwrite protection failed");
        auto sf2=base/"editor.sf2";lsfx::sfzexport::Report report;
        lsfx::sfzexport::Decode decode=[](const Path& path){lsfx::sfzexport::Audio a;a.rate=44100;a.channels=1;for(int i=0;i<8192;++i)a.pcm.push_back(float(.25*std::sin((path.filename()=="sample0001.wav"?.1:.2)*i)));return a;};
        lsfx::sfzexport::convertRegions(regions(p),p.name,sf2,decode,report);
        std::ostringstream memory(std::ios::out|std::ios::binary);lsfx::sfzexport::Report ramReport;lsfx::sfzexport::convertRegionsToStream(regions(p),p.name,memory,decode,ramReport);
        std::ifstream disk(sf2,std::ios::binary);std::string diskBytes((std::istreambuf_iterator<char>(disk)),{});require(memory.str()==diskBytes&&ramReport.regions==report.regions,"Memory SF2 differs from disk export");
        Source result(sf2);require(report.regions==7&&result.presets.count({0,0})==1&&result.ib.size()/4==8,"Direct SF2 region export failed");
        auto bad=p;bad.zones[0].low=127;rejected=false;try{bad.validate();}catch(...){rejected=true;}require(rejected,"Invalid key range accepted");
        auto advanced=p;advanced.samples[0].frames=8192;advanced.samples[1].frames=8192;auto& z=advanced.zones[0];z.startFrame=64;z.endFrame=4095;z.loopMode=1;z.loopStart=128;z.loopEnd=2047;z.ampAttack=50;z.ampHold=25;z.ampSustain=70;z.cutoff=2400;z.resonance=35;z.envFilter=1200;z.vibPitch=23;z.lfoVolume=15;z.choke=3;z.chokeTarget=4;z.reverb=20;advanced.validate(true);
        auto sf2ops=zoneOps(z,"sample.wav",Format::sf2),sfzops=zoneOps(z,"sample.wav",Format::sfz);require(sf2ops.at("off_by")=="3"&&sfzops.at("off_by")=="4"&&sfzops.at("offset")=="64"&&sfzops.at("loop_end")=="2047","Advanced region opcode values invalid");
        require(std::abs(std::stod(sf2ops.at("ampeg_hold"))-.025)<1e-8&&sf2ops.at("cutoff")=="2400","Envelope/filter parameters not mapped");
        auto broken=z;broken.loopEnd=9000;clampFrames(broken,advanced.samples[size_t(z.sample)]);require(broken.loopEnd==8191,"SF2 loop bounds not clamped to full sample");broken=z;broken.loopEnd=9000;clampFrames(broken,advanced.samples[size_t(z.sample)],Format::sfz);require(broken.loopEnd==4095,"SFZ loop bounds not clamped to playback range");
        auto converted=base/"advanced.sf2";lsfx::sfzexport::Report advancedReport;lsfx::sfzexport::convertRegions(regions(advanced),advanced.name,converted,decode,advancedReport);Source advancedSF2(converted);
        bool exclusive=false,filter=false,hold=false;for(size_t i=0;i<advancedSF2.ig.size();i+=4){auto op=u16(advancedSF2.ig,i),val=u16(advancedSF2.ig,i+2);exclusive|=op==57&&val==3;filter|=op==8&&val==uint16_t(lsfx::sfzexport::clampRound(1200*std::log2(2400.0/8.176),1500,13500));hold|=op==35&&val==uint16_t(lsfx::sfzexport::tc(.025,5000));}require(exclusive&&filter&&hold,"Expanded SF2 generators missing");
        auto changed=advanced;require(sameSound(changed,advanced),"Same project not recognized");changed.name="Renamed";require(sameSound(changed,advanced),"Name caused preview rebuild");changed.zones[0].pan=27;require(!sameSound(changed,advanced),"Changed zone not detected");
        auto sfzProject=advanced;sfzProject.format=Format::sfz;auto& rz=sfzProject.zones[0];rz.seqLength=3;rz.seqPosition=2;rz.randomLow=100;rz.randomHigh=700;rz.trigger=1;rz.filterType=1;rz.offMode=2;rz.offTime=12;rz.pitchRandom=13;rz.notePolyphony=2;rz.sustainSwitch=0;rz.lfoPitch=100;sfzProject.validate(true);
        auto ops=zoneOps(rz,"sample.wav",Format::sfz);require(ops.at("seq_length")=="3"&&ops.at("seq_position")=="2"&&ops.at("trigger")=="release"&&ops.at("fil_type")=="hpf_2p"&&ops.at("off_mode")=="time"&&ops.at("sustain_sw")=="off"&&ops.at("lfo1_pitch")=="100","SFZ articulation mapping");require(!zoneOps(rz,"sample.wav",Format::sf2).count("seq_length"),"SFZ-only fields leaked into SF2");
        auto reload=sfzProject;auto previewDir=base/"private-preview";
        {SfzPreviewFiles cache(previewDir);
            auto read=[](const Path& path){std::ifstream f(path,std::ios::binary);return std::string(std::istreambuf_iterator<char>(f),{});};
            auto one=reload;for(auto& zone:one.zones)zone.sample=0;
            auto definition=cache.prepare(one);require(read(definition).find("sample=Samples/sample0001.wav")!=std::string::npos&&!std::filesystem::exists(previewDir/"Samples/sample0002.wav"),"Native preview mapping failed");
            auto first=previewDir/"Samples/sample0001.wav";require(read(first)==std::string(a->begin(),a->end()),"Preview changed original sample bytes");
            auto marker=std::filesystem::last_write_time(first)-std::chrono::hours(1);std::filesystem::last_write_time(first,marker);marker=std::filesystem::last_write_time(first);
            for(int edit=0;edit<4;++edit){reload.zones[0].pan=edit*10;definition=cache.prepare(reload);require(read(definition).find("sample=Samples/sample0002.wav")!=std::string::npos&&read(definition).find("base64data")==std::string::npos,"Native preview reload lost sample");require(std::filesystem::last_write_time(first)==marker,"Unchanged audio rewritten");}
            require(std::filesystem::exists(previewDir/"Samples/sample0002.wav"),"Reintroduced sample not materialized");
        }require(!std::filesystem::exists(previewDir),"Private preview cache not removed");
        std::ostringstream rawArchive(std::ios::binary|std::ios::out);writeRawProject(rawArchive,"test manifest",p);auto payload=rawArchive.str();require(payload.substr(0,8)=="LSFXRAW1"&&uint8_t(payload[8])==13&&payload.substr(16,13)=="test manifest"&&payload.substr(29,1024)==std::string(a->begin(),a->end())&&payload.substr(1053)==std::string(b->begin(),b->end()),"Large archive layout or lossless sample storage failed");
        auto wrong=sfzProject;wrong.zones[0].seqPosition=4;rejected=false;try{wrong.validate();}catch(...){rejected=true;}require(rejected,"Invalid round robin accepted");
        auto more=advanced;more.zones[0].lfoPitch=120;more.zones[0].ampHoldKey=90;more.zones[0].modDecayKey=-100;lsfx::sfzexport::Report extraReport;lsfx::sfzexport::convertRegions(regions(more),more.name,base/"more.sf2",decode,extraReport);Source moreSF2(base/"more.sf2");bool lfo=false,ampKey=false,modKey=false;for(size_t i=0;i<moreSF2.ig.size();i+=4){auto op=u16(moreSF2.ig,i),val=u16(moreSF2.ig,i+2);lfo|=op==5&&val==120;ampKey|=op==39&&val==90;modKey|=op==32&&val==uint16_t(-100);}require(lfo&&ampKey&&modKey,"New SF2 generators missing");
        auto modded=advanced;auto& mzone=modded.zones[0];mzone.mods={{128+74,8,2400,0,0,false},{2+256+1024,48,600,0,0,false},{128+1,17,500,0,0,true}};
        modded.validate(true);require(!sameSound(modded,advanced),"Modulation edit ignored by preview equality");
        auto moddedRegions=regions(modded);require(moddedRegions[0].nativeMods.size()==2,"SF2 modulator export lost or mixed format");
        lsfx::sfzexport::Report modReport;auto modPath=base/"modulated.sf2";lsfx::sfzexport::convertRegions(moddedRegions,modded.name,modPath,decode,modReport);Source modSF2(modPath);bool cutoffMod=false,velocityMod=false;
        for(size_t i=0;i<modSF2.im.size();i+=10){auto src=u16(modSF2.im,i),dst=u16(modSF2.im,i+2),amount=u16(modSF2.im,i+4);cutoffMod|=src==202&&dst==8&&amount==2400;velocityMod|=src==1282&&dst==48&&amount==600;}require(cutoffMod&&velocityMod,"Native SF2 modulator bytes missing");
        modded.format=Format::sfz;auto modOps=zoneOps(mzone,"sample.wav",Format::sfz);require(std::abs(std::stod(modOps.at("pan_oncc1"))-50)<.001&&!modOps.count("cutoff_oncc74"),"SFZ CC mapping mixed formats");
        auto dup=modded;dup.zones[0].mods.push_back(dup.zones[0].mods[0]);rejected=false;try{dup.validate();}catch(...){rejected=true;}require(rejected,"Duplicate modulator accepted");
        auto invalid=modded;invalid.zones[0].mods[2].amount=1001;rejected=false;try{invalid.validate();}catch(...){rejected=true;}require(rejected,"Invalid SFZ amount accepted");
        // A library contains multiple MIDI addresses, with one shared pool.
        Project first;first.name="First";first.samples={p.samples[0]};first.addZones({0},Mapping::chromatic,60);
        Project second=first;second.name="Second";second.samples[0].bytes=std::make_shared<Blob>(*first.samples[0].bytes);second.zones[0].low=second.zones[0].high=62;
        Library lib;storeProgram(lib,first,{2,4},false);storeProgram(lib,second,{128,0},false);
        require(lib.size()==2&&lib.at({2,4}).samples[0].bytes==lib.at({128,0}).samples[0].bytes,"Program audio not shared");
        // F2/F3 navigation addresses all slots, including an entirely empty library.
        Library nav=lib;nav.emplace(Address{2,11},lib.at({2,4}));nav.emplace(Address{7,4},lib.at({2,4}));nav.emplace(Address{7,20},lib.at({2,4}));
        require(adjacentProgram({2,4},1,false)==Address{2,5}&&adjacentProgram({2,11},-1,false)==Address{2,10},"Program navigation skipped empty slots");
        require(adjacentProgram({0,0},1,false)==Address{0,1}&&adjacentProgram({0,0},1,true)==Address{1,0},"Empty library navigation failed");
        require(!adjacentProgram({2,127},1,false)&&!adjacentProgram({2,0},-1,false),"Program navigation crossed bank boundary");
        require(adjacentProgram({2,4},1,true)==Address{3,4}&&adjacentProgram({7,4},-1,true)==Address{6,4},"Bank navigation skipped empty banks");
        require(adjacentProgram({6,11},1,true)==Address{7,11}&&adjacentProgram({127,20},1,true)==Address{128,20},"Bank navigation changed program number");
        require(!adjacentProgram({128,0},1,true)&&!adjacentProgram({0,4},-1,true),"Bank navigation wrapped");
        const auto count=nav.size();auto blank=workingProgramAt(nav,{3,4},Format::sf2);
        require(blank.name=="New Instrument"&&blank.samples.empty()&&blank.zones.empty()&&blank.format==Format::sf2&&nav.size()==count,"Empty slot was not a fresh independent draft");
        require(workingProgramAt({}, {1,1},Format::sfz).format==Format::sfz,"Empty slot lost SFZ format");
        require(sameEditableProgram(workingProgramAt(nav,{2,4},Format::sf2),nav.at({2,4})),"Occupied slot not loaded");
        auto newSlot=nav;auto newWork=nav.at({2,4});newWork.name="New bank instrument";storeProgram(newSlot,newWork,{3,4},false);require(newSlot.size()==count+1&&sameEditableProgram(newSlot.at({2,4}),nav.at({2,4}))&&sameEditableProgram(workingProgramAt(newSlot,{3,4},Format::sf2),newWork),"Saving into empty bank modified existing slots");
        // F6 Delete targets either a single slot or precisely the entire selected bank.
        Library deletion=nav;deletion.emplace(Address{7,0},first);deletion.emplace(Address{7,127},second);deletion.emplace(Address{128,127},first);
        require(librarySlotCount(deletion,{7,50},true)==4&&librarySlotCount(deletion,{7,50},false)==0&&librarySlotCount(deletion,{6,0},true)==0,"Bank or program count incorrect");
        require(addressInSelection({7,127},{7,0},true)&&!addressInSelection({7,127},{7,0},false)&&!addressInSelection({128,0},{7,0},true),"Active draft selection scope incorrect");
        require(eraseLibrarySlots(deletion,{7,20},false)==1&&deletion.count({7,4})&&deletion.count({7,127}),"Program removal affected neighboring slots");
        require(eraseLibrarySlots(deletion,{7,50},true)==3&&librarySlotCount(deletion,{7,0},true)==0&&deletion.count({2,4})&&deletion.count({128,127}),"Bank removal affected another bank");
        require(eraseLibrarySlots(deletion,{7,0},true)==0&&eraseLibrarySlots(deletion,{128,0},true)==2&&deletion.count({2,11}),"Empty or final bank removal failed");
        auto cleared=workingProgramAt(deletion,{7,4},Format::sf2);require(cleared.samples.empty()&&cleared.zones.empty(),"Removed slot not editable as empty");
        storeProgram(deletion,first,{7,4},false);require(deletion.count({7,4})&&sameEditableProgram(deletion.at({7,4}),first)&&nav.count({7,20}),"Cleared bank could not be refilled independently");
        auto working=nav.at({2,4});require(matchingProgram(nav,working,{2,11})==Address{2,11}&&matchingProgram(nav,working,{0,0})==Address{2,4},"Working program lookup failed");
        working.name="Changed";require(!sameEditableProgram(working,nav.at({2,4})),"Renamed program treated as clean");
        working=nav.at({2,4});working.zones[0].pan=31;require(!sameEditableProgram(working,nav.at({2,4}))&&nav.at({2,4}).zones[0].pan==0,"Uncommitted edit not isolated");
        working=nav.at({2,4});working.samples[0].name="Changed sample";require(!sameEditableProgram(working,nav.at({2,4})),"Changed sample metadata treated as clean");

        require(packLibrary(second,lib).pool.samples.size()==1,"Duplicate archive sample");
        second.name="Uncommitted";second.zones[0].pan=99;require(lib.at({128,0}).name=="Second"&&lib.at({128,0}).zones[0].pan==0,"Working draft changed saved program");
        rejected=false;try{storeProgram(lib,second,{2,4},false);}catch(...){rejected=true;}require(rejected&&lib.at({2,4}).name=="First","Unconfirmed overwrite accepted");
        auto libPath=base/"library.sf2";{std::ofstream f(libPath,std::ios::binary);writeSF2Library(second,lib,f,[&](const Sample&){return decode(Path("sample0001.wav"));});}
        Source libSF2(libPath);require(libSF2.presets.size()==2&&libSF2.presets.count({2,4})&&libSF2.presets.count({128,0}),"Library SF2 lost bank/program addresses");require(libSF2.sh.size()/46==2,"Library SF2 duplicated sample");require(libSF2.ih.size()/22==3&&u16(libSF2.ih,42)==1&&u16(libSF2.ih,64)==2,"Library instrument boundaries invalid");
        require(std::string(libSF2.ph.begin(),libSF2.ph.begin()+5)=="First"&&std::string(libSF2.ph.begin()+38,libSF2.ph.begin()+44)=="Second","Export used draft name instead of saved program");
        // A single project can now store both native formats without conversion.
        auto mixed=lib;auto nativeSfz=first;nativeSfz.format=Format::sfz;nativeSfz.name="Native SFZ";nativeSfz.zones[0].level=350;nativeSfz.zones[0].mods={{129,17,100,0,0,true}};
        storeProgram(mixed,nativeSfz,{3,5},false);require(mixed.size()==3&&mixed.at({3,5}).format==Format::sfz&&mixed.at({2,4}).format==Format::sf2&&mixed.at({3,5}).zones[0].level==350,"Mixed format store lost native settings");
        require(packLibrary(nativeSfz,mixed).pool.samples.size()==1&&workingProgramAt(mixed,{2,4},Format::sfz).format==Format::sf2&&workingProgramAt(mixed,{3,5},Format::sf2).format==Format::sfz,"Mixed program navigation or sample dedup failed");
        auto mixedPath=base/"mixed.sf2";lsfx::sfzexport::Report mixedReport;{std::ofstream f(mixedPath,std::ios::binary);writeSF2Library(nativeSfz,mixed,f,[&](const Sample&){return decode(Path("sample0001.wav"));},&mixedReport);}
        Source mixedSF2(mixedPath);require(mixedSF2.presets.size()==3&&mixedSF2.presets.count({2,4})&&mixedSF2.presets.count({3,5})&&mixedSF2.presets.count({128,0}),"Mixed SF2 export lost address");require(mixed.at({3,5}).format==Format::sfz&&mixed.at({3,5}).zones[0].level==350,"Export mutated native program");
        auto single=exportSFZ(first,base/"single-from-sf2");require(single.filename()=="single-from-sf2.sfz"&&std::filesystem::exists(single.parent_path()/"Samples"/sampleFilename(0,first.samples[0]))&&!std::filesystem::exists(single.parent_path()/"Programs.csv"),"Single SF2 to SFZ export incorrect");
        require(regions(nativeSfz).front().ops.count("pan_oncc1")&&regions(nativeSfz).front().editorAttenuation==-1,"SFZ conversion dropped native CC or gain");
        auto zlib=lib;for(auto& item:zlib)item.second.format=Format::sfz;second.format=Format::sfz;auto zpath=exportSFZLibrary(second,zlib,base/"library-sfz");require(std::filesystem::exists(zpath/"Bank002_Program004.sfz")&&std::filesystem::exists(zpath/"Bank128_Program000.sfz")&&std::filesystem::exists(zpath/"Programs.csv"),"SFZ library files missing");require(std::distance(std::filesystem::directory_iterator(zpath/"Samples"),std::filesystem::directory_iterator{})==1,"SFZ library duplicated samples");
        rejected=false;try{exportSFZLibrary(second,zlib,zpath);}catch(...){rejected=true;}require(rejected,"Library export overwrite accepted");
        // A selected source address becomes an independent, editable draft.
        require(legacyLevel(-20,Format::sf2)==-800&&legacyLevel(-20,Format::sfz)==-2000,"Legacy level migration failed");
        auto exact=lib.at({2,4});exact.zones[0].level=-1236;exact.zones[0].nativeGenerators={{17,13,0},{34,-8123,0},{37,17,100}};auto exactPath=base/"exact.sf2";lsfx::sfzexport::Report exactReport;lsfx::sfzexport::convertRegions(regions(exact),exact.name,exactPath,decode,exactReport);
        auto exactImport=importSF2Program(exactPath,0,0).project;auto& ez=exactImport.zones[0];require(ez.level==-1236&&sf2FileAttenuation(ez.level)==309&&std::abs(sf2VoiceAttenuation(ez.level)-123.6)<1e-8,"SF2 attenuation changed on import");
        require(activeNativeGenerators(ez).at(17)==13&&activeNativeGenerators(ez).at(34)==-8123&&activeNativeGenerators(ez).at(37)==17,"Native generator precision lost");
        auto exactRound=base/"exact-round.sf2";lsfx::sfzexport::Report roundReport;lsfx::sfzexport::convertRegions(regions(exactImport),exactImport.name,exactRound,decode,roundReport);auto roundImport=importSF2Program(exactRound,0,0).project;require(roundImport.zones[0].level==ez.level&&activeNativeGenerators(roundImport.zones[0])==activeNativeGenerators(ez),"SF2 exact generator round trip failed");
        ez.pan=20;require(!activeNativeGenerators(ez).count(17),"Changed UI parameter retained stale native value");
        SourceImport modImport;std::vector<Modulation> mods;mergePresetImportMods(modImport,mods,{{0x502,48,100,0,0,false}});require(mods.size()==1&&mods[0].amount==1060,"Preset velocity modulator lost default amount");
        // TEST49: contextual destinations, native fixed generators, larger modulation tables,
        // unsupported raw records and base values beyond the display range survive import/export.
        auto coverage=lib.at({2,4});auto& cz=coverage.zones[0];cz.fixedKey=64;cz.fixedVelocity=83;
        cz.nativeGenerators={{51,60,cz.pitch},{52,23,cz.pitch},{48,1600,cz.level},{56,1300,cz.keyTrack}};
        cz.mods.clear();for(int dest:{0,1,2,3,4,12,45,50,51,56,46,47,54,57,58}){require(modDestination(dest)&&validMod({129,dest,15,0,0,false}),"Missing SF2 destination");cz.mods.push_back({129,dest,15,0,0,false});}
        for(int cc=10;cc<90;++cc)if(validSF2CC(cc))cz.mods.push_back({128+cc,8,cc,0,0,false});
        cz.mods.push_back({0x1010,8,123,0,3,false});require(cz.mods.size()>48,"Test must exceed old limit");
        auto cp=base/"coverage49.sf2";lsfx::sfzexport::Report cr;lsfx::sfzexport::convertRegions(regions(coverage),coverage.name,cp,decode,cr);
        auto ci=importSF2Program(cp,0,0);const auto& czi=ci.project.zones[0];require(czi.fixedKey==64&&czi.fixedVelocity==83,"Fixed key/velocity lost");
        require(czi.mods==cz.mods&&ci.warnings.count("Non-standard SF2 modulator preserved; inactive in editor preview"),"Native modulator records lost or altered");
        require(activeNativeGenerators(czi).at(51)==60&&activeNativeGenerators(czi).at(52)==23&&activeNativeGenerators(czi).at(48)==1600&&activeNativeGenerators(czi).at(56)==1300,"Native base generator lost");
        auto cp2=base/"coverage49-round.sf2";lsfx::sfzexport::Report cr2;lsfx::sfzexport::convertRegions(regions(ci.project),ci.project.name,cp2,decode,cr2);auto ci2=importSF2Program(cp2,0,0);require(ci2.project.zones[0].mods==czi.mods&&activeNativeGenerators(ci2.project.zones[0])==activeNativeGenerators(czi),"Expanded native roundtrip failed");
        std::vector<Modulation> pitchMods;mergePresetImportMods(modImport,pitchMods,{{0x20e,52,100,16,0,false}});require(pitchMods[0].amount==12800,"Pitch bend default lost in preset merge");
        std::cout<<"PASS: extended SF2 modulation destinations, fixed key/velocity, native range and record roundtrip\n";
        auto imported=importSF2Program(libPath,2,4);require(imported.project.name=="First"&&imported.project.zones.size()==1&&imported.project.zones[0].low==60&&imported.project.samples[0].frames==8192,"Selected SF2 program import failed");
        auto full=importSF2Library(libPath);require(full.programs.size()==2&&full.programs.count({2,4})&&full.programs.count({128,0}),"Whole SF2 import lost addresses");
        require(full.project.name=="First"&&full.project.samples[0].bytes==full.programs.at({2,4}).samples[0].bytes&&full.programs.at({2,4}).samples[0].bytes==full.programs.at({128,0}).samples[0].bytes,"Whole SF2 import did not share audio");
        auto sourceBytes=std::filesystem::file_size(libPath);full.project.zones[0].pan=31;require(full.programs.at({2,4}).zones[0].pan!=31,"Whole bank draft modified stored slot");
        storeProgram(full.programs,full.project,{2,4},true);require(full.programs.at({2,4}).zones[0].pan==31&&full.programs.at({128,0}).zones[0].pan!=31,"Editing one imported program changed another");
        require(std::filesystem::file_size(libPath)==sourceBytes,"Bank import changed source file");
        auto offline=base/"offline-bank.sf2";std::filesystem::copy_file(libPath,offline);auto resident=importSF2Library(offline);std::filesystem::remove(offline);
        auto offlineOut=base/"offline-export.sf2";{std::ofstream f(offlineOut,std::ios::binary);writeSF2Library(resident.project,resident.programs,f,[](const Sample& s){lsfx::sfzexport::Audio a;a.rate=int(u32(*s.bytes,24));a.channels=1;auto width=u16(*s.bytes,34)/8;for(size_t i=44;i<44+u32(*s.bytes,40);i+=width){if(width==2)a.pcm.push_back(signed16(u16(*s.bytes,i))/32768.f);else a.pcm.push_back((signed16(u16(*s.bytes,i+1))*256+(*s.bytes)[i])/8388608.f);}return a;});}auto offlineImported=importSF2Library(offlineOut);require(offlineImported.programs.size()==2&&offlineImported.programs.count({128,0}),"Offline export lost bank addresses");
        // A whole bank can have more zones than a single working instrument.
        Library larger;auto repeated=resident.project;repeated.zones.assign(1025,repeated.zones.front());for(int i=0;i<5;++i)larger.emplace(Address{0,i},repeated);
        require(packLibrary(repeated,larger).pool.samples.size()==1,"Large library shared pool failed");auto bigPath=base/"large-library.sf2";{std::ofstream f(bigPath,std::ios::binary);writeSF2Library(repeated,larger,f,[](const Sample& s){lsfx::sfzexport::Audio a;a.rate=int(u32(*s.bytes,24));a.channels=1;auto width=u16(*s.bytes,34)/8;for(size_t i=44;i<44+u32(*s.bytes,40);i+=width){if(width==2)a.pcm.push_back(signed16(u16(*s.bytes,i))/32768.f);else a.pcm.push_back((signed16(u16(*s.bytes,i+1))*256+(*s.bytes)[i])/8388608.f);}return a;});}auto bigImport=importSF2Library(bigPath);require(bigImport.programs.size()==5&&bigImport.programs.at({0,4}).zones.size()==1025,"Large library export/import exceeded former 4096-zone limit");
        {Library expanded;auto large=resident.project;large.zones.assign(5000,large.zones.front());for(int i=0;i<7;++i)expanded.emplace(Address{0,i},large);auto packed=packLibrary(large,expanded);require(packed.pool.samples.size()==1&&packed.refs.size()==8,"Expanded editor library failed");std::cout<<"PASS: 5000 zones per program, 35000 stored zones, shared PCM\n";}
        auto drum=importSF2Program(libPath,128,0);require(drum.project.name=="Second"&&drum.project.zones[0].low==62,"SF2 drum bank import failed");
        auto rich=importSF2Program(modPath,0,0);const auto& importedZone=rich.project.zones[0];require(importedZone.loopMode==1&&importedZone.loopEnd-importedZone.loopStart==1919&&std::abs(importedZone.cutoff-2400)<=2&&importedZone.ampAttack==50&&importedZone.mods.size()==2,"SF2 loop, envelope, filter or modulation import failed");
        // Patch actual SF2 headers in a copy, never the source file. Native loop ends are exclusive.
        auto repairFixture=[&](const char* name,int kind){Source src(modPath);auto bytes=src.read(0,size_t(src.fileSize));auto tagAt=std::search(bytes.begin(),bytes.end(),src.sh.begin(),src.sh.end());require(tagAt!=bytes.end(),"Cannot locate test sample headers");size_t h=size_t(tagAt-bytes.begin());auto a=u32(bytes,h+20),b=u32(bytes,h+24);require(b-a>32,"Fixture sample too short");
            if(kind==0){put32(bytes,h+28,a+20);put32(bytes,h+32,a+4);} // reversed
            if(kind==1){put32(bytes,h+28,a+8);put32(bytes,h+32,a+8);} // zero length
            if(kind==2){put32(bytes,h+28,a-1u);put32(bytes,h+32,0xffffffffu);} // beyond PCM
            auto dest=base/name;{std::ofstream f(dest,std::ios::binary);f.write(reinterpret_cast<const char*>(bytes.data()),std::streamsize(bytes.size()));}
            auto bank=importSF2Library(dest);Source unchanged(dest);require(unchanged.read(0,size_t(unchanged.fileSize))==bytes,"Import altered source bytes");return bank.project.zones.front();};
        auto reversed=repairFixture("reversed-loop.sf2",0);require(reversed.loopMode==1&&reversed.loopStart==4&&reversed.loopEnd==19,"Reversed loop not repaired");
        auto zero=repairFixture("zero-loop.sf2",1);require(zero.loopMode==0,"Zero-length loop not disabled");
        auto outside=repairFixture("outside-loop.sf2",2);require(outside.loopMode==1&&outside.loopStart==0&&outside.loopEnd>=0,"Out-of-range loop not repaired");
        auto trimmed=exactImport;auto& tz=trimmed.zones[0];tz.startFrame=64;tz.endFrame=4095;tz.loopMode=1;tz.loopStart=32;tz.loopEnd=6000;trimmed.validate(true);
        auto trimPath=base/"loop-outside-playback.sf2";lsfx::sfzexport::Report trimReport;lsfx::sfzexport::convertRegions(regions(trimmed),trimmed.name,trimPath,decode,trimReport);
        auto trimImported=importSF2Program(trimPath,0,0).project;const auto& tr=trimImported.zones[0];require(tr.loopMode==1&&tr.startFrame-tr.loopStart==32&&tr.loopEnd-tr.endFrame==1905,"Loop outside playback range lost on export/import");
        rejected=false;try{importSF2Program(libPath,2,5);}catch(...){rejected=true;}require(rejected,"Missing source program accepted");
        auto source=base/"loaded.sfz";{std::ofstream f(source);f<<"<global> sample=sample.wav ampeg_attack=0.05\n<group> lovel=10 hivel=100 cutoff=2400\n<region> key=C4 volume=6.25 amplitude=50 loop_mode=loop_continuous loop_start=16 loop_end=255 pitch_oncc1=50\n<region> key=D4 volume=8.75 seq_length=2 seq_position=2 sw_last=36\n";}
        int reads=0;auto sfzIn=importSFZProgram(source,[&](const Path& f){++reads;require(f.filename()=="sample.wav","SFZ path resolution failed");return ImportedAudio{{"sample.wav","wav",a,0,60,8192},-1,-1};});
        require(reads==1&&sfzIn.project.samples.size()==1&&sfzIn.project.zones.size()==2,"SFZ sample sharing or region import failed");const auto& sz=sfzIn.project.zones[0];require(sz.level==23&&sfzIn.project.zones[1].level==875&&std::abs(std::stod(zoneOps(sfzIn.project.zones[1],"sample.wav",Format::sfz).at("volume"))-8.75)<1e-8,"SFZ positive or fractional gain lost");require(sz.root==60&&sz.low==60&&sz.high==60&&sz.lowVel==10&&sz.highVel==100&&sz.ampAttack==50&&sz.cutoff==2400&&sz.loopStart==16&&sz.loopEnd==255&&sz.mods.size()==1,"SFZ mapping, envelope, loop or modulation failed");require(sfzIn.project.zones[1].seqPosition==2&&sfzIn.warnings.count("Unsupported SFZ opcode sw_last"),"SFZ articulation or unsupported opcode warning failed");
        auto partial=base/"partial-editor.sfz";{std::ofstream f(partial);f<<"<region> sample=missing.wav key=40\n<region> sample=good.wav key=41\n<region> sample=missing.wav key=42\n";}int missingReads=0;
        auto partialImport=importSFZProgram(partial,[&](const Path& f){if(f.filename()=="missing.wav"){++missingReads;throw lsfx::sfzexport::SampleUnavailable("SFZ sample not found");}return ImportedAudio{{"good.wav","wav",a,0,60,8192},-1,-1};});require(missingReads==1&&partialImport.project.zones.size()==1&&partialImport.project.zones.front().low==41&&partialImport.warnings.size()>=3,"Editable partial SFZ import failed");
        // TEST57: mapped destination addresses, native formats, selected draft,
        // repeated assets and missing-program recovery, independent of JUCE.
        {std::vector<lsfx::sf2export::Entry> map{{libPath,2,4,0,9},{source,0,0,7,20},{libPath,2,4,3,7},{partial,0,0,128,127}};
        auto readMapped=[&](const lsfx::sf2export::Entry& e)->SourceImport{if(e.path==libPath)return importSF2Program(e.path,e.sourceBank,e.sourceProgram);if(e.path==source)return sfzIn;throw lsfx::sfzexport::NoSampleRegions("No playable sampled regions remain");};
        std::atomic<int> progress{0};auto mapped=importMappedPrograms(map,readMapped,Address{7,20},nullptr,&progress);
        require(mapped.programs.size()==3&&mapped.programs.count({0,9})&&mapped.programs.count({3,7})&&mapped.programs.count({7,20})&&!mapped.programs.count({2,4})&&!mapped.programs.count({128,127}),"Mapped destination addresses changed");
        require(mapped.project.format==Format::sfz&&mapped.programs.at({0,9}).format==Format::sf2&&mapped.programs.at({0,9}).samples[0].bytes==mapped.programs.at({3,7}).samples[0].bytes,"Mapped import lost native format, preferred slot or shared samples");
        require(progress.load()==80&&std::any_of(mapped.warnings.begin(),mapped.warnings.end(),[](const auto& w){return w.find("Bank 128, Program 127")!=std::string::npos;}),"Mapped import lost report");
        auto one=importMappedPrograms(std::vector<lsfx::sf2export::Entry>{map.front()},readMapped);auto path=exportSFZ(one.project,base/"map-single");require(std::filesystem::exists(path),"Single mapped SFZ export missing");
        std::atomic<bool> cancel{true};bool stopped=false;try{importMappedPrograms(map,readMapped,{},&cancel);}catch(const std::exception&){stopped=true;}require(stopped,"Cancelled map import accepted");
        stopped=false;try{exportSFZ(one.project,base/"cancelled-map-single",&cancel);}catch(const std::exception&){stopped=true;}require(stopped&&!std::filesystem::exists(base/"cancelled-map-single"),"Cancelled SFZ left files");
        std::cout<<"PASS: resolved mixed map transfer, exact destination slots, shared samples, current SFZ extraction, partial recovery and cancellation\n";}
        std::cout<<"PASS: editable SF2/SFZ source import, selected MIDI addresses, loop/envelope/modulation and unsupported opcode diagnostics\n";
        std::cout<<"PASS: multi-program library, shared sample pool, address preservation and non-destructive SF2/SFZ export\n";
        // A 24-bit sample with odd frame count and nonzero low bytes must survive
        // the ordinary SFZ converter, native SF2 assembler, editor import and F6 writer.
        const std::vector<int> exactPcm={-8388608,-8388607,-65537,-256,-1,0,1,127,128,255,256,65537,8388607};
        auto exactAudio=[&](const Path&){lsfx::sfzexport::Audio a;a.rate=44100;a.channels=1;for(int q:exactPcm)a.pcm.push_back(float(q)/8388608.f);return a;};
        // Pad the tiny fixture to a playable odd-length sample, preserving exact data.
        auto audio24=[&](const Path& path){auto a=exactAudio(path);while(a.pcm.size()<129)a.pcm.push_back(float(0x123456)/8388608.f);return a;};
        auto pcm24file=base/"pcm24.sf2";lsfx::sfzexport::Report hi;lsfx::sfzexport::Region r24{{{"sample","source.wav"},{"key","60"},{"bend_up","700"},{"bend_down","-700"},{"amp_veltrack","60"},{"group","1"},{"off_by","1"}},base};
        lsfx::sfzexport::convertRegions({r24},"24-bit fixture",pcm24file,audio24,hi);Source high(pcm24file);require(high.low.pos&&high.low.size==high.pcm.size/2+(high.pcm.size/2&1),"Invalid sm24 size or padding");
        auto check24=[&](Source& src){auto at=u32(src.sh,20);auto upper=src.read(src.pcm.pos+2*at,exactPcm.size()*2),lower=src.readLow(at,exactPcm.size());for(size_t i=0;i<exactPcm.size();++i)require(signed16(u16(upper,i*2))*256+lower[i]==exactPcm[i],"24-bit PCM changed");};check24(high);
        auto merged24=base/"merged24.sf2";auto mergedReport=exportFile({{pcm24file,0,0,0,0}},merged24);Source merged(merged24);check24(merged);require(mergedReport.bits==24,"Default export not 24 bit");
        auto imported24=importSF2Program(merged24,0,0).project;auto bytes24=imported24.samples.at(0).bytes;require(u16(*bytes24,34)==24&&u32(*bytes24,40)==129*3&&bytes24->size()==44+129*3+1,"Editor WAV lost bit depth or padding");for(size_t i=0;i<exactPcm.size();++i)require(signed16(u16(*bytes24,45+i*3))*256+(*bytes24)[44+i*3]==exactPcm[i],"Editor WAV PCM changed");
        Library lib24;storeProgram(lib24,imported24,{0,0},false);auto round24=base/"round24.sf2";auto decodeWav24=[](const Sample& s){lsfx::sfzexport::Audio a;a.rate=44100;a.channels=1;auto& b=*s.bytes;for(size_t i=44;i<44+u32(b,40);i+=3)a.pcm.push_back((signed16(u16(b,i+1))*256+b[i])/8388608.f);return a;};{std::ofstream f(round24,std::ios::binary);writeSF2Library(imported24,lib24,f,decodeWav24);}Source round(round24);check24(round);
        auto down16=base/"down16.sf2";exportFile({{pcm24file,0,0,0,0}},down16,nullptr,nullptr,false);Source down(down16);require(!down.low.pos,"16 bit option has sm24");
        auto direct16=base/"direct16.sf2";lsfx::sfzexport::Report lo;lsfx::sfzexport::convertRegions({r24},"16-bit fixture",direct16,audio24,lo,nullptr,false,false);Source direct(direct16);require(!direct.low.pos&&lo.bits==16,"SFZ 16-bit option failed");
        auto other24=base/"other24.sf2";lsfx::sfzexport::Report different;lsfx::sfzexport::convertRegions({r24},"Other",other24,[&](const Path& path){auto a=audio24(path);a.pcm[7]=126.f/8388608.f;return a;},different);auto differentBank=base/"different24.sf2";auto diff=exportFile({{pcm24file,0,0,0,0,true},{other24,0,0,0,1,true}},differentBank);require(diff.storedFrames==2*(129+46),"Sharing ignored low bytes");
        std::cout<<"PASS: exact 24-bit PCM, odd sm24 padding, 16-bit option, editor WAV and F6 roundtrip, dedup includes low bytes\n";
        std::cout<<"PASS: editor sample sharing, four mapping modes, range validation, non-destructive SFZ package and direct SF2 export\n";
    } catch(const std::exception& e){std::cerr<<"FAIL: "<<e.what()<<'\n';return 1;}
}
