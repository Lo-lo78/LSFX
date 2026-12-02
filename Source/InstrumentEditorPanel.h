// Included inside Plugin.cpp's private namespace, after Keyed and speak.
class InstrumentEditorPanel final : public juce::Component, private juce::Timer, private juce::FocusChangeListener {
    using Project=lsfx::instrument::Project;
    using Format=lsfx::instrument::Format;
    using Mapping=lsfx::instrument::Mapping;
    using Zone=lsfx::instrument::Zone;
    using Draft=lsfx::instrument::Draft;
    using Button=Keyed<juce::TextButton>;
    struct JobResult {std::optional<Project> project;std::optional<lsfx::instrument::Library> programs;juce::File file;juce::String message,importFailureReport,exportReport;std::set<std::string> warnings;std::vector<Preset> choices;std::optional<lsfx::instrument::Address> activeAddress;bool splitNeeded=false;};
public:
    InstrumentEditorPanel(Draft& d,std::function<void()> close,std::function<void(const Project&,int)> preview,std::function<juce::String()> previewStatus,std::function<void()> panic,std::vector<Preset> sources={},int current=-1)
        :draft(d),closeAction(std::move(close)),previewAction(std::move(preview)),statusAction(std::move(previewStatus)),panicAction(std::move(panic)),loadedSources(std::move(sources)),currentSourceCode(current) {
        setWantsKeyboardFocus(false);setFocusContainerType(juce::Component::FocusContainerType::keyboardFocusContainer);
        setup(format,"Format",10,[this]{chooseLoadedSource();});format.setDescription("Up or Down selects SF2 or SFZ. Enter selects a loaded program. Tab moves to Bank without importing");setup(loadedPicker,"Loaded programs",19,[this]{acceptLoadedSource();});loadedPicker.setDescription("Arrows select a program. Enter imports. Tab moves to project Bank without importing. Escape returns to format");setup(editBank,"Bank",11);setup(editProgram,"Program",12);editBank.setDescription("Choose any project bank, including empty banks. Enter moves to Program");editProgram.setDescription("Choose any program, including empty slots. Enter opens F2");setup(name,"Instrument name",13);name.setMultiLine(false);name.setInputRestrictions(60);name.setTabKeyUsedAsCharacter(false);name.setText(lsfx::instrument::js(draft.project.name),false);
        name.onTextChange=[this]{if(!busy){auto n=name.getText().trim();if(n.isNotEmpty()&&n.getNumBytesAsUTF8()<=256&&draft.project.name!=lsfx::instrument::ss(n)){draft.project.name=lsfx::instrument::ss(n);draft.dirty=true;}}};
        name.onFocusLost=[this]{name.setText(lsfx::instrument::js(draft.project.name),false);};
        setup(newProject,"New project",14,[this]{newDraft();});setup(importInstrumentButton,"Import instrument",15,[this]{browseSourceInstrument();});importInstrumentButton.setDescription("Import one SF2 program or SFZ into the working slot without replacing the library");setup(importLibraryButton,"Import library",16,[this]{browseSourceLibrary();});importLibraryButton.setDescription("Import every SF2 program or one SFZ into a new independent editable project. Original files remain unchanged");setup(importMapButton,"Import current LSFX map",22,[this]{importCurrentMap();});importMapButton.setDescription("Copy all mapped programs into an independent editor project, keeping bank and program addresses");setup(openProject,"Open project",17,[this]{browseOpen();});setup(newInstrument,"New instrument",18,[this]{newWork();});
        setup(sampleCell,"Samples",10,[this]{enterSample();});sampleCell.setDescription("Ctrl Shift Up or Down changes program; Ctrl Alt Up or Down changes bank");setup(zonePicker,"Sample zones",16,[this]{acceptZone();});setup(importButton,"Import audio samples",11,[this]{browseImport();});setup(mappingMode,"Import mapping mode",12,[this]{changeMode(1);});setup(chromaticStart,"Chromatic start note",13,[this]{changeStart(1);});setup(removeSample,"Remove unused sample",14,[this]{deleteSample();});setup(addZoneButton,"Add selected sample as zone",15,[this]{addZone();});
        setup(zoneCell,"Mapping grid",10,[this]{say(zoneCell,zoneText());});zoneCell.setDescription("Ctrl Shift Up or Down changes program; Ctrl Alt Up or Down changes bank");setup(duplicateZone,"Duplicate zone",11,[this]{duplicate();});setup(deleteZone,"Delete zone",12,[this]{deleteCurrentZone();});
        setup(modCell,"Modulation",10,[this]{say(modCell,modText());});setup(sourceCell,"Modulation source",11,[this]{focus(modCell);say(modCell,modText());});
        setup(projectBank,"Project bank",10);setup(projectProgram,"Project program",11);projectBank.setDescription("Select bank. Enter moves to Program. Delete clears the entire selected bank after confirmation");projectProgram.setDescription("Enter saves the instrument. Space loads the saved instrument. Delete removes a saved program");
        for(int i=0;i<=128;++i){projectBank.addItem("Bank "+number3(i),i+1);editBank.addItem("Bank "+number3(i),i+1);}
        editBank.onChange=[this]{if(!busy&&!confirmAction&&editBank.getSelectedId()>0){auto dest=lsfx::instrument::Address{editBank.getSelectedId()-1,programIndex};updateProgramList();selectWorkingAddress(dest,0,&editBank);}};
        editProgram.onChange=[this]{if(!busy&&!confirmAction&&editProgram.getSelectedId()>0){auto dest=lsfx::instrument::Address{bankIndex,editProgram.getSelectedId()-1};updateProgramList();selectWorkingAddress(dest,0,&editProgram);}};
        projectBank.onChange=[this]{if(!busy){bankIndex=std::max(0,projectBank.getSelectedId()-1);updateProgramList();}};
        projectProgram.onChange=[this]{if(!busy)programIndex=std::max(0,projectProgram.getSelectedId()-1);};
        setup(saveButton,"Save project",12,[this]{save(false);});setup(saveAsButton,"Save project as",13,[this]{save(true);});setup(exportButton,"Export SF2 library",14,[this]{chooseExportDepth();});exportButton.setDescription("Opens a menu to choose 24 or 16 bit.");setup(exportSfzButton,"Export current instrument as SFZ",15,[this]{requestExport(false);});setup(libraryInfoButton,"Library information",16,[this]{showLibraryInfo();});
        setup(confirmButton,"Confirm",20,[this]{finishConfirm(true);});setup(cancelButton,"Cancel",21,[this]{finishConfirm(false);});confirmButton.setVisible(false);cancelButton.setVisible(false);
        setup(closeButton,"Close instrument editor",30,[this]{closeEditor();});
        details.setAccessible(false);details.setJustificationType(juce::Justification::centredLeft);addAndMakeVisible(details);
        message.setAccessible(false);message.setTitle("Instrument editor status");message.setJustificationType(juce::Justification::centredLeft);addAndMakeVisible(message);
        const auto& pos=draft.position;page=juce::jlimit(0,5,pos.page);modSource=pos.modSource;modRow=pos.modRow;modColumn=pos.modColumn;sampleIndex=pos.sample;zoneIndex=pos.zone;column=pos.parameter;modeIndex=juce::jlimit(0,3,pos.mode);startNote=juce::jlimit(0,127,pos.start);stepIndex=juce::jlimit(0,int(std::size(steps))-1,pos.step);lastFocus=pos.focus;bankIndex=std::clamp(pos.bank,0,128);programIndex=std::clamp(pos.program,0,127);
        juce::StringArray hints;for(const auto* id:{"previousProgram","nextProgram","previousBank","nextBank"}){auto key=shortcuts.hint(id);if(key.isNotEmpty())hints.add(key+" "+juce::String(lsfx::shortcuts::definitions[size_t(lsfx::shortcuts::indexOf(id))].name).fromFirstOccurrenceOf(": ",false,false));}const auto keyHints=hints.joinIntoString("; ");
        sampleCell.setDescription(keyHints);zoneCell.setDescription(keyHints);editProgram.setDescription("Choose any program, including empty slots. Enter opens Samples");
        updateAll();showPage(page,false);juce::Desktop::getInstance().addFocusChangeListener(this);
    }
    ~InstrumentEditorPanel() override {cancelExport.store(true);rememberPosition();juce::Desktop::getInstance().removeFocusChangeListener(this);stopTimer();chooser.reset();if(worker.joinable())worker.join();}
    void activate(){if(!loadedSources.empty()){if(p().samples.empty()&&draft.programs.empty()&&draft.savedFile==juce::File{}){if(auto* active=findPreset(loadedSources,currentSourceCode))p().format=presetIsSfz(*active)?Format::sfz:Format::sf2;}page=0;lastFocus=10;}showPage(page,false);auto* c=rememberedControl();focus(*c);say(*c,(c==&zoneCell?zoneContext()+", "+zoneText():c==&sampleCell?sampleText():c==&modCell?modText():c==&projectBank?projectBank.getText():c==&projectProgram?projectProgram.getText():c==&editBank?editBank.getText():c==&editProgram?editProgram.getText():c->getTitle())+themeSuffix());refreshPreview();startTimerHz(5);}
    void paint(juce::Graphics& g) override {
        g.fillAll(juce::Colour(0xff202429));
        if(picking&&!pickerZones.empty()&&!gridBounds.isEmpty()){g.setFont(juce::FontOptions(15.0f));const int first=(pickerIndex/8)*8;for(int j=first;j<std::min(first+8,int(pickerZones.size()));++j){const auto& z=p().zones[size_t(pickerZones[size_t(j)])];auto cell=juce::Rectangle<int>(gridBounds.getX(),gridBounds.getY()+(j-first)*30,gridBounds.getWidth(),30).reduced(2);g.setColour(j==pickerIndex?juce::Colour(0xff3d536c):juce::Colour(0xff2b3036));g.fillRoundedRectangle(cell.toFloat(),3);g.setColour(juce::Colours::white);g.drawFittedText("Zone "+juce::String(pickerZones[size_t(j)]+1)+", keys "+juce::String(z.low)+"–"+juce::String(z.high)+", velocity "+juce::String(z.lowVel)+"–"+juce::String(z.highVel),cell.reduced(5,1),juce::Justification::centredLeft,1);}return;}
        if(page!=2||p().zones.empty()||gridBounds.isEmpty())return;
        const int first=(column/16)*16,w=gridBounds.getWidth()/2,h=gridBounds.getHeight()/8;
        auto params=parameters();g.setFont(juce::FontOptions(13.0f));
        for(int i=first;i<std::min(first+16,int(params.size()));++i){int k=i-first;auto cell=juce::Rectangle<int>(gridBounds.getX()+(k/8)*w,gridBounds.getY()+(k%8)*h,w,h).reduced(2);
            g.setColour(i==column?juce::Colour(0xff3d536c):juce::Colour(0xff2b3036));g.fillRoundedRectangle(cell.toFloat(),3);g.setColour(juce::Colours::white);g.drawFittedText(parameterText(i),cell.reduced(5,1),juce::Justification::centredLeft,1);}
    }
    void resized() override {
        auto r=getLocalBounds().reduced(12);gridBounds={};
        r.removeFromTop(8);message.setBounds(r.removeFromTop(44));details.setBounds(r.removeFromTop(50));r.removeFromTop(8);
        closeButton.setBounds(r.removeFromBottom(40).removeFromRight(220));
        auto put=[&](juce::Component& c){c.setBounds(r.removeFromTop(40).reduced(0,3));};
        if(confirmAction){put(cancelButton);put(confirmButton);return;}
        if(sourcePicking){put(loadedPicker);return;}
        if(page==0){put(format);put(editBank);put(editProgram);put(name);put(newProject);put(importInstrumentButton);put(importLibraryButton);put(importMapButton);put(openProject);put(newInstrument);}
        else if(page==1){if(picking){put(zonePicker);gridBounds=r;}else{put(sampleCell);put(importButton);put(mappingMode);put(chromaticStart);put(removeSample);put(addZoneButton);}}
        else if(page==2){put(zoneCell);auto actions=r.removeFromBottom(40);duplicateZone.setBounds(actions.removeFromLeft(actions.getWidth()/2).reduced(2));deleteZone.setBounds(actions.reduced(2));gridBounds=r;}
        else if(page==3||page==4){if(page==4)put(sourceCell);put(modCell);}
        else {put(projectBank);put(projectProgram);put(saveButton);put(saveAsButton);put(exportButton);put(exportSfzButton);put(libraryInfoButton);}
    }
private:
    Draft& draft;std::function<void()> closeAction;
    lsfx::shortcuts::Settings shortcuts=lsfx::shortcuts::Settings::load();
    std::array<bool,3> keyboardModes{keyboardTheme("zones"),keyboardTheme("destination"),keyboardTheme("source")};
    bool keyboardActive() const {return page>=2&&page<=4&&keyboardModes[size_t(page-2)];}
    juce::String themeSuffix() const {return keyboardActive()?juce::String(", Keyboard"):juce::String{};}
    bool handleKeyboardGrid(int key,bool alt,bool ctrl,bool shift,juce::Component* origin){
        if(!keyboardActive()||ctrl||shift||!(origin==&zoneCell||origin==&modCell))return false;
        using K=juce::KeyPress;using namespace lsfx::parameterKeyboard;
        const bool zone=origin==&zoneCell;
        const int count=zone?(p().zones.empty()?0:int(parameters().size())):int(filteredMods().size())*modColumns();
        const int current=zone?column:modRow*modColumns()+modColumn;
        int target=-1;
        if(alt&&(key==K::upKey||key==K::downKey))target=blockTarget(current,key==K::upKey?-1:1,count);
        else if(!alt&&keyOffset(key)>=0)target=keyTarget(current,keyOffset(key),count);
        else if(!alt&&(key==K::upKey||key==K::downKey||key==K::leftKey||key==K::rightKey||key==K::pageUpKey||key==K::pageDownKey||key==K::homeKey||key==K::endKey||key==K::backspaceKey)){
            if(zone)editZone(key);else if(key!=K::backspaceKey||modColumn==1)editMod(key,true,false);return true;
        }else return false;
        if(target>=0){if(target!=current){if(zone)column=target;else{modRow=target/modColumns();modColumn=target%modColumns();}updateAll();}say(*origin,zone?zoneText():modText());}return true;
    }
    std::function<void(const Project&,int)> previewAction;std::function<juce::String()> statusAction;std::function<void()> panicAction;
    int rawSample=-1;juce::String previousPreviewStatus;
    void refreshPreview(){rawSample=-1;previewAction(p(),-1);}
    void auditionSample(){if(p().samples.empty())return;if(rawSample==sampleIndex){refreshPreview();notify("Mapped MIDI preview");}else{rawSample=sampleIndex;previewAction(p(),rawSample);notify("Audition sample "+lsfx::instrument::js(p().samples[size_t(sampleIndex)].name));}}
    void timerCallback() override {tryExportReturn();auto status=statusAction();if(status==previousPreviewStatus)return;previousPreviewStatus=status;if(status=="Preview: sample ended"&&rawSample>=0){refreshPreview();return;}if(status.startsWith("Preview error")){if(!busy&&!chooser)notify(status);} }
    Button loadedPicker,format,newProject,importInstrumentButton,importLibraryButton,importMapButton,openProject,sampleCell,zonePicker,modCell,sourceCell,importButton,mappingMode,chromaticStart,removeSample,addZoneButton,zoneCell,duplicateZone,deleteZone,saveButton,saveAsButton,exportButton,exportSfzButton,libraryInfoButton,newInstrument,confirmButton,cancelButton,closeButton;
    Keyed<juce::ComboBox> editBank,editProgram,projectBank,projectProgram;std::function<void()> confirmAction;juce::Component* confirmOrigin=nullptr;int bankIndex=0,programIndex=0;
    Keyed<juce::TextEditor> name;
    juce::String lastImportReport,lastEditorExportReport;
    juce::Label message,details;juce::Rectangle<int> gridBounds;
    int page=0,sampleIndex=0,zoneIndex=0,column=0,modeIndex=0,startNote=60,stepIndex=0,lastFocus=10;
    std::atomic<bool> cancelExport{false};bool cancellableExport=false;
    bool busy=false,picking=false;int pickerIndex=0,modSource=129,modRow=0,modColumn=0;
    std::vector<int> pickerZones;
    std::vector<Preset> loadedSources,sourceChoices;int currentSourceCode=-1,sourceChoiceIndex=0;bool sourcePicking=false,sourceFromDisk=false;
    std::vector<Project>& undo=draft.undo;std::vector<Project>& redo=draft.redo;std::optional<Zone>& clipboard=draft.clipboard;
    void globalFocusChanged(juce::Component* c) override {if(c&&isParentOf(c)&&c->getExplicitFocusOrder()>0)lastFocus=c->getExplicitFocusOrder();}
    void rememberPosition(){if(confirmAction&&confirmOrigin)lastFocus=confirmOrigin->getExplicitFocusOrder();draft.position={page,sampleIndex,zoneIndex,column,modeIndex,startNote,stepIndex,lastFocus,modSource,modRow,modColumn,bankIndex,programIndex};}
    juce::Component* rememberedControl(){for(int i=0;i<getNumChildComponents();++i){auto* c=getChildComponent(i);if(c->isVisible()&&c->getWantsKeyboardFocus()&&c->getExplicitFocusOrder()==lastFocus)return c;}return &primary();}
    std::unique_ptr<juce::FileChooser> chooser;std::thread worker;
    bool exportReturnPending=false,exportIsSF2=true,exportDepthMenuOpen=false;juce::uint32 exportReturnedAt=0;juce::String exportReturnMessage;
    static constexpr int steps[]={1,5,10,20,50,100,500,1000,10000};
    template<class C> void setup(Keyed<C>& c,const juce::String& text,int order){c.setName(text);c.setTitle(text);c.setExplicitFocusOrder(order);c.setWantsKeyboardFocus(true);c.keyHandler=[this](const juce::KeyPress& k,juce::Component* origin){return handle(k,origin);};addAndMakeVisible(c);}
    void setup(Button& b,const juce::String& text,int order,std::function<void()> action){setup<juce::TextButton>(b,text,order);b.setButtonText(text);b.onClick=[this,action=std::move(action)]{if(!busy&&!chooser)action();};}
    static void label(Button& b,const juce::String& text){if(b.getButtonText()!=text){b.setButtonText(text);b.setName(text);b.setTitle(text);}}
    void say(juce::Component& c,const juce::String& text){speak(c,text);}
    void focus(juce::Component& c){if(c.isShowing()){lastFocus=c.getExplicitFocusOrder();c.grabKeyboardFocus();}}
    juce::Component& primary(){if(page==0)return sourcePicking?loadedPicker:format;if(page==1)return picking?zonePicker:sampleCell;if(page==2)return zoneCell;if(page==3)return modCell;if(page==4)return sourceCell;return projectBank;}
    void notify(const juce::String& text){message.setText(text,juce::dontSendNotification);message.setTitle(text);if(auto* c=juce::Component::getCurrentlyFocusedComponent();c&&isParentOf(c))say(*c,text);}
    void focusAfterDialog(){focus(*rememberedControl());juce::Component::SafePointer<InstrumentEditorPanel> safe(this);juce::Timer::callAfterDelay(150,[safe]{if(auto* p=safe.getComponent();p&&p->isShowing()&&p->getPeer()&&p->getPeer()->isFocused()&&!p->chooser){auto* c=juce::Component::getCurrentlyFocusedComponent();if(!c||!p->isParentOf(c))p->focus(*p->rememberedControl());}});}
    void tryExportReturn(){
        if(!exportReturnPending)return;
        if(page!=5||juce::Time::getMillisecondCounter()-exportReturnedAt>5000u){exportReturnPending=false;return;}
        auto* peer=getPeer();if(chooser||!isShowing()||!peer)return;
#if JUCE_WINDOWS
        if(!peer->isFocused()){
            const auto hwnd=reinterpret_cast<HWND>(peer->getNativeHandle());
            const auto foreground=GetForegroundWindow();const auto nativeFocus=GetFocus();
            if(hwnd&&foreground&&GetAncestor(hwnd,GA_ROOT)==GetAncestor(foreground,GA_ROOT)
                &&(!nativeFocus||nativeFocus==hwnd||IsChild(nativeFocus,hwnd)))peer->grabFocus();
        }
#endif
        if(!peer->isFocused())return;
        auto& target=exportIsSF2?exportButton:exportSfzButton;focus(target);
        if(!target.hasKeyboardFocus(true))return;
        exportReturnPending=false;
        juce::AccessibilityHandler::clearCurrentlyFocusedHandler();
        if(auto* h=target.getAccessibilityHandler())h->grabFocus();
        if(exportReturnMessage.isNotEmpty())say(target,exportReturnMessage);
    }
    void returnFromExport(const juce::String& text={}){
        lastFocus=(exportIsSF2?exportButton:exportSfzButton).getExplicitFocusOrder();exportReturnMessage=text;
        if(text.isNotEmpty()){message.setText(text,juce::dontSendNotification);message.setTitle(text);}
        exportReturnedAt=juce::Time::getMillisecondCounter();exportReturnPending=true;
        // The native dialog can release its HWND after its completion callback.
        juce::Component::SafePointer<InstrumentEditorPanel> safe(this);
        juce::Timer::callAfterDelay(150,[safe]{if(auto* e=safe.getComponent())e->tryExportReturn();});
    }
    void showPage(int n,bool grab=true){if(busy&&grab)return;if(n!=1&&rawSample>=0)refreshPreview();if(n==4&&page==2&&!sfzMode()){auto params=parameters();if(column>=0&&column<int(params.size())&&(params[size_t(column)]->member==&Zone::lowVel||params[size_t(column)]->member==&Zone::highVel))modSource=2;}else if(n==4&&page==3){auto rows=filteredMods();if(!rows.empty())modSource=p().zones[size_t(zoneIndex)].mods[size_t(rows[size_t(std::clamp(modRow,0,int(rows.size())-1))])].source&255;}picking=false;sourcePicking=false;loadedPicker.setVisible(false);page=juce::jlimit(0,5,n);
        std::array<juce::Component*,10> a{&format,&editBank,&editProgram,&name,&newProject,&importInstrumentButton,&importLibraryButton,&importMapButton,&openProject,&newInstrument};std::array<juce::Component*,6> b{&sampleCell,&importButton,&mappingMode,&chromaticStart,&removeSample,&addZoneButton};std::array<juce::Component*,3> c{&zoneCell,&duplicateZone,&deleteZone};std::array<juce::Component*,7> d{&projectBank,&projectProgram,&saveButton,&saveAsButton,&exportButton,&exportSfzButton,&libraryInfoButton};for(auto* p:a)p->setVisible(page==0);for(auto* p:b)p->setVisible(page==1);for(auto* p:c)p->setVisible(page==2);for(auto* p:d)p->setVisible(page==5);zonePicker.setVisible(false);modCell.setVisible(page==3||page==4);sourceCell.setVisible(page==4);updateAll();resized();if(grab){focus(primary());say(primary(),(page==0?format.getButtonText():page==1?sampleText():page==2?zoneContext()+", "+zoneText():page==3?modText():page==4?sourceCell.getButtonText():projectBank.getText())+themeSuffix());}}
    Project& p(){return draft.project;}const Project& p() const{return draft.project;}
    juce::String sampleText() const {if(p().samples.empty())return "No samples. Enter to import";auto& s=p().samples[size_t(sampleIndex)];return "Sample "+juce::String(sampleIndex+1)+" of "+juce::String(int(p().samples.size()))+", "+lsfx::instrument::js(s.name)+", Root "+juce::String(s.root);}
    using Param=lsfx::instrument::ZoneParam;
    std::vector<const Param*> parameters() const {std::vector<const Param*> out;for(const auto& param:lsfx::instrument::zoneParams)if((!param.sfzOnly||p().format==Format::sfz)&&(!param.sf2Only||p().format==Format::sf2))out.push_back(&param);return out;}
    juce::String zoneContext() const {return p().zones.empty()?juce::String("No zones"):"Zone "+juce::String(zoneIndex+1)+" of "+juce::String(int(p().zones.size()));}
    juce::String parameterText(int i) const {
        if(p().zones.empty())return "No zones";
        const auto params=parameters();if(i<0||i>=int(params.size()))return {};
        const auto& param=*params[size_t(i)];const auto& z=p().zones[size_t(zoneIndex)];const int n=z.*param.member;juce::String v;
        if(param.member==&Zone::sample)v=lsfx::instrument::js(p().samples[size_t(n)].name);
        else if(param.member==&Zone::loopMode){static const char* modes[]={"Off","Continuous","Sustain","One shot"};v=modes[std::clamp(n,0,3)];}
        else if(param.member==&Zone::trigger){static const char* names[]={"Attack","Release","First","Legato"};v=names[n];}
        else if(param.member==&Zone::offMode){static const char* names[]={"Fast","Normal","Time"};v=names[n];}
        else if(param.member==&Zone::filterType){static const char* names[]={"Low pass 2 pole","High pass 2 pole","Band pass 2 pole","Band reject 2 pole","Low pass 1 pole","High pass 1 pole"};v=names[n];}
        else if(param.member==&Zone::sustainSwitch)v=n?"On":"Off";
        else if((param.member==&Zone::fixedKey||param.member==&Zone::fixedVelocity)&&n<0)v="Off";
        else if(param.member==&Zone::notePolyphony&&n==0)v="Unlimited";
        else if(juce::String(param.unit)=="0.1 percent")v=juce::String(n/10.0,1)+" percent";
        else if(param.member==&Zone::pan)v=n==0?juce::String("Center"):juce::String(std::abs(n))+" percent "+(n<0?"left":"right");
        else if((param.member==&Zone::endFrame||param.member==&Zone::loopEnd)&&n<0)v="End";
        else if((param.member==&Zone::choke||param.member==&Zone::chokeTarget)&&n==0)v="Off";
        else if(juce::String(param.unit)=="mHz")v=juce::String(n/1000.0,3)+" Hz";
        else if(juce::String(param.unit)=="0.01 dB")v=juce::String(n/100.0,2)+" dB";
        else if(juce::String(param.unit)=="0.1 dB")v=juce::String(n/10.0,1)+" dB";
        else {v=juce::String(n);if(*param.unit)v+=" "+juce::String(param.unit);}
        return juce::String(param.name)+", "+v;
    }
    juce::String zoneText() const {return p().zones.empty()?juce::String("No mapping zones. Open Samples to import audio"):parameterText(column);}
    void syncSample(){if(!p().zones.empty())sampleIndex=p().zones[size_t(std::clamp(zoneIndex,0,int(p().zones.size())-1))].sample;}
    
    void moveZone(int d,juce::Component* origin){if(p().zones.empty())return;int n=std::clamp(zoneIndex+d,0,int(p().zones.size())-1);if(n==zoneIndex)return;zoneIndex=n;if(rawSample>=0)refreshPreview();updateAll();say(*origin,zoneContext()+", "+(page==2?zoneText():page==3||page==4?modText():lsfx::instrument::js(p().samples[size_t(p().zones[size_t(zoneIndex)].sample)].name)));}
    void updateAll(){sampleIndex=juce::jlimit(0,juce::jmax(0,int(p().samples.size())-1),sampleIndex);zoneIndex=juce::jlimit(0,juce::jmax(0,int(p().zones.size())-1),zoneIndex);column=juce::jlimit(0,int(parameters().size())-1,column);
        updateModLabels();label(format,p().format==Format::sf2?"Format: SF2":"Format: SFZ");label(sampleCell,sampleText());label(zoneCell,zoneText());
        static const char* modes[]={"Layer","Chromatic","Multisample","Velocity layers"};label(mappingMode,juce::String("Import mapping: ")+modes[modeIndex]);label(chromaticStart,"Chromatic start note: "+juce::String(startNote));if(page==0||page==5)updateProgramList();
        details.setText((page>=1?zoneContext()+". ":juce::String{})+juce::String(int(p().samples.size()))+" unique samples, "+juce::String(int(draft.programs.size()))+" saved programs, "+juce::String(int(p().zones.size()))+" zones, "+juce::String(double(p().bytes())/1048576.0,2)+" MiB source audio"+(draft.dirty?". Unsaved changes.":"."),juce::dontSendNotification);repaint();
    }
    void pruneHistory(){while(undo.size()>24)undo.erase(undo.begin());while(redo.size()>24)redo.erase(redo.begin());auto total=[&]{std::set<const lsfx::instrument::Blob*> seen;size_t n=0;auto scan=[&](const Project& q){for(auto& s:q.samples)if(s.bytes&&seen.insert(s.bytes.get()).second)n+=s.bytes->size();};scan(p());for(auto& item:draft.programs)scan(item.second);const auto baseline=n;for(auto& q:undo)scan(q);for(auto& q:redo)scan(q);return n-baseline;};while(total()>lsfx::instrument::maxHistoryBytes){if(!undo.empty())undo.erase(undo.begin());else if(!redo.empty())redo.erase(redo.begin());else break;}}
    void snapshot(){undo.push_back(p());redo.clear();pruneHistory();}
    void changed(){draft.dirty=true;pruneHistory();updateAll();refreshPreview();}
    void history(bool forward){auto& a=forward?redo:undo;auto& b=forward?undo:redo;if(a.empty())return;b.push_back(p());p()=std::move(a.back());a.pop_back();name.setText(lsfx::instrument::js(p().name),false);changed();notify(forward?"Redo":"Undo");}
    void toggleFormat(){
        if(!p().zones.empty()||!p().samples.empty()){notify("Format belongs to this instrument. Choose an empty slot or New instrument to change it. Export format is independent");return;}
        snapshot();p().format=p().format==Format::sf2?Format::sfz:Format::sf2;changed();say(format,format.getButtonText());
    }
    void changeMode(int d){const int n=juce::jlimit(0,3,modeIndex+d);if(n==modeIndex)return;modeIndex=n;updateAll();say(mappingMode,mappingMode.getButtonText());}
    void changeStart(int d){const int n=juce::jlimit(0,127,startNote+d);if(n==startNote)return;startNote=n;updateAll();say(chromaticStart,chromaticStart.getButtonText());}
    void newDraft(){
        // A saved or unsaved project can always be abandoned explicitly.
        askConfirm("Start a new empty project? Current editor contents will be cleared. Saved files remain unchanged",[this]{
            lsfx::instrument::startNewProject(draft);
            const auto& pos=draft.position;
            sampleIndex=pos.sample;zoneIndex=pos.zone;column=pos.parameter;
            modeIndex=pos.mode;startNote=pos.start;stepIndex=pos.step;
            modSource=pos.modSource;modRow=pos.modRow;modColumn=pos.modColumn;
            bankIndex=pos.bank;programIndex=pos.program;lastFocus=pos.focus;
            pickerZones.clear();pickerIndex=0;sourceChoices.clear();sourceChoiceIndex=0;
            name.setText(lsfx::instrument::js(p().name),false);
            refreshPreview();showPage(pos.page,false);updateProgramList();
            focus(format);notify("New empty instrument project. "+format.getButtonText());
        });
    }
    void closeEditor(){if(busy||chooser)return;rememberPosition();auto callback=closeAction;if(callback)callback();}
    void deleteSample(){if(p().samples.empty())return;auto copy=p();if(!copy.removeSample(size_t(sampleIndex))){notify("Sample is used by a mapping zone. Delete its zones first");return;}snapshot();p()=std::move(copy);changed();notify(sampleText());}
    void addZone(){if(p().samples.empty())return;if(p().zones.size()>=lsfx::instrument::maxZones){notify("Zone limit reached");return;}snapshot();p().addZones({sampleIndex},Mapping::layer);zoneIndex=int(p().zones.size())-1;column=0;changed();showPage(2);}
    void duplicate(){if(p().zones.empty())return;if(p().zones.size()>=lsfx::instrument::maxZones){notify("Zone limit reached");return;}auto z=p().zones[size_t(zoneIndex)];snapshot();p().zones.insert(p().zones.begin()+zoneIndex+1,z);++zoneIndex;changed();focus(zoneCell);say(zoneCell,zoneText());}
    void deleteCurrentZone(){if(p().zones.empty())return;snapshot();p().zones.erase(p().zones.begin()+zoneIndex);changed();focus(zoneCell);say(zoneCell,zoneText());}
    void enterSample(){if(p().samples.empty()){browseImport();return;}pickerZones.clear();for(int i=0;i<int(p().zones.size());++i)if(p().zones[size_t(i)].sample==sampleIndex)pickerZones.push_back(i);if(pickerZones.empty()){notify("No zones for this sample. Insert to add zone");return;}if(pickerZones.size()==1){zoneIndex=pickerZones[0];showPage(2);return;}auto it=std::find(pickerZones.begin(),pickerZones.end(),zoneIndex);pickerIndex=it==pickerZones.end()?0:int(it-pickerZones.begin());picking=true;for(auto* c:std::array<juce::Component*,6>{&sampleCell,&importButton,&mappingMode,&chromaticStart,&removeSample,&addZoneButton})c->setVisible(false);zonePicker.setVisible(true);resized();focus(zonePicker);announcePicker();}
    void announcePicker(){const auto i=pickerZones[size_t(pickerIndex)];const auto& z=p().zones[size_t(i)];auto text="Zone "+juce::String(i+1)+", "+juce::String(pickerIndex+1)+" of "+juce::String(int(pickerZones.size()))+", keys "+juce::String(z.low)+" to "+juce::String(z.high)+", velocity "+juce::String(z.lowVel)+" to "+juce::String(z.highVel);label(zonePicker,text);repaint();say(zonePicker,text);}
    void acceptZone(){if(!picking||pickerZones.empty())return;zoneIndex=pickerZones[size_t(pickerIndex)];showPage(2);}
    using Mod=lsfx::instrument::Modulation;
    bool sfzMode()const{return p().format==Format::sfz;}
    std::vector<int> contextDestinations()const{std::vector<int> out;auto params=parameters();if(column<0||column>=int(params.size()))return out;for(auto& d:lsfx::instrument::modDestinations)if(std::string(d.key)==params[size_t(column)]->key&&(!sfzMode()||d.sfzOpcode))out.push_back(d.id);return out;}
    int currentDestination()const{auto d=contextDestinations();return d.empty()?-1:d.front();}
    bool matchesDestination(int id)const{auto d=contextDestinations();return std::find(d.begin(),d.end(),id)!=d.end();}
    std::vector<int> sources(bool secondary=false)const{std::vector<int> a;if(!sfzMode()){if(secondary)a.push_back(0);for(int n:{2,3,10,13,14,16})a.push_back(n);}for(int i=1;i<=119;++i)if(sfzMode()?lsfx::instrument::validCC(i):lsfx::instrument::validSF2CC(i))a.push_back(128+i);if(!sfzMode()&&!p().zones.empty()&&zoneIndex<int(p().zones.size()))for(auto& m:p().zones[size_t(zoneIndex)].mods)if(!m.sfz){int n=(secondary?m.secondary:m.source)&255;if(std::find(a.begin(),a.end(),n)==a.end())a.push_back(n);}return a;}
    juce::String sourceName(int n)const{if(n&128)return "CC "+juce::String(n&127);switch(n&127){case 0:return "None";case 2:return "Velocity";case 3:return "MIDI Note";case 10:return "Poly Aftertouch";case 13:return "Channel Aftertouch";case 14:return "Pitch Bend";case 16:return "Pitch Bend Sensitivity";default:return "Unknown source "+juce::String(n&127);}}
    std::vector<int> destinations()const{std::vector<int> a;for(auto& d:lsfx::instrument::modDestinations)if(!sfzMode()||d.sfzOpcode)a.push_back(d.id);if(!sfzMode()&&!p().zones.empty()&&zoneIndex<int(p().zones.size()))for(auto& m:p().zones[size_t(zoneIndex)].mods)if(!m.sfz&&std::find(a.begin(),a.end(),m.destination)==a.end())a.push_back(m.destination);return a;}
    juce::String destName(int id)const{if(auto* d=lsfx::instrument::modDestination(id))return sfzMode()&&id==48?juce::String("Level"):sfzMode()&&id==52?juce::String("Pitch"):juce::String(d->name);return id<0?juce::String("Not modulatable"):"Native destination "+juce::String(id);}
    std::vector<int> filteredMods()const{std::vector<int> a;if(p().zones.empty()||zoneIndex>=int(p().zones.size()))return a;const auto& mods=p().zones[size_t(zoneIndex)].mods;for(int i=0;i<int(mods.size());++i){auto& m=mods[size_t(i)];if(m.sfz!=sfzMode())continue;if(page==3?matchesDestination(m.destination):(m.source&255)==modSource)a.push_back(i);}return a;}
    int modColumns()const{return sfzMode()?2:page==3?11:10;}
    static int cycleValue(const std::vector<int>& a,int v,int delta){if(a.empty())return v;auto it=std::find(a.begin(),a.end(),v);int n=it==a.end()?0:int(it-a.begin());return a[size_t(std::clamp(n+delta,0,int(a.size())-1))];}
    juce::String modText()const{if(p().zones.empty())return "No zones";if(page==3&&currentDestination()<0)return juce::String(parameters()[size_t(column)]->name)+", not modulatable in this format";auto rows=filteredMods();auto context=page==3?juce::String(parameters()[size_t(column)]->name):sourceName(modSource);if(rows.empty())return context+", No custom modulators. Insert to add"+(sfzMode()?juce::String():"; Control Insert for standard defaults");const auto& m=p().zones[size_t(zoneIndex)].mods[size_t(rows[size_t(std::clamp(modRow,0,int(rows.size())-1))])];auto pref=context+", "+(!lsfx::instrument::validMod(m)?juce::String("Native inactive, "):juce::String())+"Modulator "+juce::String(modRow+1)+" of "+juce::String(int(rows.size()))+", ";const char* curves[]={"Linear","Concave","Convex","Switch"};switch(modColumn){case 0:return pref+(page==3?"Source, "+sourceName(m.source)+", "+destName(m.destination):"Destination, "+destName(m.destination));case 1:{auto* d=lsfx::instrument::modDestination(m.destination);if(m.sfz)return pref+"Amount, "+juce::String(m.amount*d->sfzScale,2)+(m.destination==48||m.destination==9?" dB":m.destination==17?" percent":" cents");return pref+"Amount, "+juce::String(m.amount)+" "+(d?d->unit:"native units");}case 2:return pref+"Curve, "+((m.source>>10)<=3?juce::String(curves[m.source>>10]):"Native "+juce::String(m.source>>10));case 3:return pref+"Direction, "+((m.source&256)?"Negative":"Positive");case 4:return pref+"Polarity, "+((m.source&512)?"Bipolar":"Unipolar");case 5:return pref+"Secondary source, "+sourceName(m.secondary);case 6:return pref+"Secondary curve, "+((m.secondary>>10)<=3?juce::String(curves[m.secondary>>10]):"Native "+juce::String(m.secondary>>10));case 7:return pref+"Secondary direction, "+((m.secondary&256)?"Negative":"Positive");case 8:return pref+"Secondary polarity, "+((m.secondary&512)?"Bipolar":"Unipolar");case 10:return pref+"Destination, "+destName(m.destination);default:return pref+"Transform, "+(m.transform==2?juce::String("Absolute"):m.transform==0?juce::String("Linear"):"Native "+juce::String(m.transform));}}
    void updateModLabels(){auto src=sources();if(std::find(src.begin(),src.end(),modSource)==src.end())modSource=src.front();auto rows=filteredMods();if(page==3||page==4)modRow=std::clamp(modRow,0,std::max(0,int(rows.size())-1));modColumn=std::clamp(modColumn,0,modColumns()-1);label(sourceCell,"Source: "+sourceName(modSource));if(page==3||page==4)label(modCell,modText());}
    void changeSource(int d){int n=cycleValue(sources(),modSource,d);if(n==modSource)return;modSource=n;modRow=0;updateAll();say(sourceCell,sourceCell.getButtonText());}
    void addMod(){if(p().zones.empty()||(page==3&&currentDestination()<0))return;auto& mods=p().zones[size_t(zoneIndex)].mods;if(mods.size()>=lsfx::instrument::maxZoneMods){notify("Modulator limit reached");return;}Mod m;m.sfz=sfzMode();m.source=modSource;m.destination=currentDestination();auto candidates=page==3?sources():destinations();if(page==3){auto it=std::find(candidates.begin(),candidates.end(),modSource);if(it!=candidates.end())std::rotate(candidates.begin(),it,candidates.end());}for(int x:candidates){if(page==3)m.source=x;else m.destination=x;if(lsfx::instrument::validMod(m)&&std::none_of(mods.begin(),mods.end(),[&](const Mod& a){return lsfx::instrument::sameModIdentity(a,m);})){snapshot();mods.push_back(m);modRow=int(filteredMods().size())-1;modColumn=1;changed();say(modCell,modText());return;}}notify("No unused modulation assignment");}
    void addDefaultMods(){if(sfzMode()||p().zones.empty())return;auto& mods=p().zones[size_t(zoneIndex)].mods;std::vector<Mod> added;for(const auto& m:lsfx::instrument::sf2DefaultMods)if((page==3?matchesDestination(m.destination):(m.source&255)==modSource)&&std::none_of(mods.begin(),mods.end(),[&](const Mod& a){return lsfx::instrument::sameModIdentity(a,m);}))added.push_back(m);if(added.empty()){notify("No additional standard default modulators in this context");return;}if(added.size()>lsfx::instrument::maxZoneMods-mods.size()){notify("Modulator limit reached");return;}snapshot();mods.insert(mods.end(),added.begin(),added.end());modRow=int(filteredMods().size())-int(added.size());modColumn=1;changed();focus(modCell);say(modCell,modText());}
    void deleteMod(){auto rows=filteredMods();if(rows.empty())return;snapshot();auto& mods=p().zones[size_t(zoneIndex)].mods;mods.erase(mods.begin()+rows[size_t(modRow)]);changed();say(modCell,modText());}
    void editMod(int key,bool alt,bool ctrl){auto rows=filteredMods();if(rows.empty())return;int n=modRow,c=modColumn;const int dir=(key==juce::KeyPress::upKey||key==juce::KeyPress::pageUpKey||key==juce::KeyPress::homeKey)?1:-1;const int choiceDelta=key==juce::KeyPress::homeKey?10000:key==juce::KeyPress::endKey?-10000:key==juce::KeyPress::pageUpKey?10:key==juce::KeyPress::pageDownKey?-10:dir;
        if(!alt){if(key==juce::KeyPress::upKey)--n;else if(key==juce::KeyPress::downKey)++n;else if(key==juce::KeyPress::leftKey)--c;else if(key==juce::KeyPress::rightKey)++c;else if(key==juce::KeyPress::pageUpKey)n-=5;else if(key==juce::KeyPress::pageDownKey)n+=5;else if(key==juce::KeyPress::homeKey){n=0;if(ctrl)c=0;}else if(key==juce::KeyPress::endKey){n=int(rows.size())-1;if(ctrl)c=modColumns()-1;}n=std::clamp(n,0,int(rows.size())-1);c=std::clamp(c,0,modColumns()-1);if(n==modRow&&c==modColumn)return;modRow=n;modColumn=c;updateAll();say(modCell,modText());return;}
        auto& mods=p().zones[size_t(zoneIndex)].mods;int i=rows[size_t(modRow)];auto m=mods[size_t(i)];if(key==juce::KeyPress::leftKey||key==juce::KeyPress::rightKey){int x=std::clamp(stepIndex+(key==juce::KeyPress::rightKey?1:-1),0,int(std::size(steps))-1);if(x!=stepIndex){stepIndex=x;say(modCell,"Step "+juce::String(steps[x]));}return;}
        if(modColumn==1){int step=steps[stepIndex]*(key==juce::KeyPress::pageUpKey||key==juce::KeyPress::pageDownKey?10:1);int hi=m.sfz?lsfx::instrument::sfzAmountLimit(m.destination):32767,lo=m.sfz?-hi:-32768;m.amount=key==juce::KeyPress::homeKey?hi:key==juce::KeyPress::endKey?lo:key==juce::KeyPress::backspaceKey?0:std::clamp(m.amount+dir*step,lo,hi);}
        else if(modColumn==0){if(page==3)m.source=(m.source&~255)|cycleValue(sources(),m.source&255,choiceDelta);else {m.destination=cycleValue(destinations(),m.destination,choiceDelta);if(m.sfz){int lim=lsfx::instrument::sfzAmountLimit(m.destination);m.amount=std::clamp(m.amount,-lim,lim);}}}
        else if(modColumn==2)m.source=(m.source&1023)|(std::clamp((m.source>>10)+choiceDelta,0,3)<<10);
        else if(modColumn==3)m.source=(m.source&~256)|(dir>0?256:0);
        else if(modColumn==4)m.source=(m.source&~512)|(dir>0?512:0);
        else if(modColumn==5){int val=cycleValue(sources(true),m.secondary&255,choiceDelta);m.secondary=val?((m.secondary&~255)|val):0;}
        else if(modColumn==6&&m.secondary)m.secondary=(m.secondary&1023)|(std::clamp((m.secondary>>10)+choiceDelta,0,3)<<10);
        else if(modColumn==7&&m.secondary)m.secondary=(m.secondary&~256)|(dir>0?256:0);
        else if(modColumn==8&&m.secondary)m.secondary=(m.secondary&~512)|(dir>0?512:0);
        else if(modColumn==9)m.transform=dir>0?2:0;
        else if(modColumn==10&&page==3)m.destination=cycleValue(contextDestinations(),m.destination,choiceDelta);
        if(m==mods[size_t(i)])return;if(!lsfx::instrument::storedMod(m))return;for(int j=0;j<int(mods.size());++j)if(j!=i&&lsfx::instrument::sameModIdentity(mods[size_t(j)],m)){notify("Modulator already exists");return;}snapshot();mods[size_t(i)]=m;changed();say(modCell,modText());}
    void navigateSample(int code,bool ctrl){if(p().samples.empty())return;int n=sampleIndex;if(code==juce::KeyPress::upKey)--n;else if(code==juce::KeyPress::downKey)++n;else if(code==juce::KeyPress::pageUpKey)n-=5;else if(code==juce::KeyPress::pageDownKey)n+=5;else if(code==juce::KeyPress::homeKey)n=0;else if(code==juce::KeyPress::endKey)n=int(p().samples.size())-1;else return;(void)ctrl;n=juce::jlimit(0,int(p().samples.size())-1,n);if(n==sampleIndex)return;sampleIndex=n;if(rawSample>=0)refreshPreview();updateAll();say(sampleCell,sampleText());}
    void navigateZone(int code,bool ctrl){if(p().zones.empty())return;using Move=lsfx::GridMove;Move m;
        if(code==juce::KeyPress::upKey)m=Move::up;else if(code==juce::KeyPress::downKey)m=Move::down;else if(code==juce::KeyPress::leftKey)m=Move::left;else if(code==juce::KeyPress::rightKey)m=Move::right;else if(code==juce::KeyPress::pageUpKey)m=Move::pageUp;else if(code==juce::KeyPress::pageDownKey)m=Move::pageDown;else if(code==juce::KeyPress::homeKey)m=Move::home;else if(code==juce::KeyPress::endKey)m=Move::end;else return;
        int n=lsfx::gridDestination(column,int(parameters().size()),8,m,ctrl);if(n==column)return;column=n;updateAll();say(zoneCell,zoneText());}
    void editZone(int code){if(p().zones.empty())return;if(code==juce::KeyPress::leftKey||code==juce::KeyPress::rightKey){int n=juce::jlimit(0,int(std::size(steps))-1,stepIndex+(code==juce::KeyPress::rightKey?1:-1));if(n!=stepIndex){stepIndex=n;auto* param=parameters()[size_t(column)];if(param->member==&Zone::level)say(zoneCell,"Step "+juce::String(steps[n]*(p().format==Format::sf2?.04:.01),2)+" dB");else say(zoneCell,"Step "+juce::String(steps[n]));}return;}
        auto z=p().zones[size_t(zoneIndex)];const auto& param=*parameters()[size_t(column)];auto member=param.member;int lo=param.lo,hi=param.hi;
        if(member==&Zone::level&&p().format==Format::sf2){lo=lsfx::instrument::sf2MinLevel;hi=0;}
        const auto& sample=p().samples[size_t(z.sample)];int last=lsfx::instrument::lastFrame(sample),end=lsfx::instrument::effectiveEnd(z,sample);
        if(member==&Zone::sample)hi=int(p().samples.size())-1;else if(member==&Zone::low)hi=z.high;else if(member==&Zone::high)lo=z.low;else if(member==&Zone::lowVel)hi=z.highVel;else if(member==&Zone::highVel)lo=z.lowVel;
        else if(member==&Zone::seqPosition)hi=z.seqLength;else if(member==&Zone::seqLength)lo=z.seqPosition;else if(member==&Zone::randomLow)hi=z.randomHigh;else if(member==&Zone::randomHigh)lo=z.randomLow;else if(member==&Zone::offsetRandom)hi=end-z.startFrame;
        else if(member==&Zone::loopMode)hi=p().format==Format::sf2?2:3;else if(member==&Zone::startFrame)hi=end;else if(member==&Zone::endFrame)hi=last;else if(member==&Zone::loopStart){lo=p().format==Format::sf2&&z.loopMode?0:z.startFrame;hi=lsfx::instrument::effectiveLoopEnd(z,sample);}else if(member==&Zone::loopEnd)hi=p().format==Format::sf2&&z.loopMode?last:end;
        int64_t n=z.*member;int step=(member==&Zone::sample||member==&Zone::loopMode||member==&Zone::trigger||member==&Zone::offMode||member==&Zone::filterType||member==&Zone::sustainSwitch)?1:steps[stepIndex];if(member==&Zone::level&&p().format==Format::sf2)step*=4;if(code==juce::KeyPress::backspaceKey)n=param.def;else if(code==juce::KeyPress::homeKey)n=hi;else if(code==juce::KeyPress::endKey)n=lo;else if(code==juce::KeyPress::upKey)n+=step;else if(code==juce::KeyPress::downKey)n-=step;else if(code==juce::KeyPress::pageUpKey)n+=step*10;else if(code==juce::KeyPress::pageDownKey)n-=step*10;else return;n=std::clamp<int64_t>(n,lo,hi);if(n==z.*member&&!(code==juce::KeyPress::backspaceKey&&std::any_of(z.nativeGenerators.begin(),z.nativeGenerators.end(),[&](const auto& g){return lsfx::instrument::nativeGeneratorMember(g.id)==member;})))return;z.*member=int(n);z.nativeGenerators.erase(std::remove_if(z.nativeGenerators.begin(),z.nativeGenerators.end(),[&](const auto& g){return lsfx::instrument::nativeGeneratorMember(g.id)==member;}),z.nativeGenerators.end());
        if(member==&Zone::sample){z.startFrame=z.loopStart=z.offsetRandom=0;z.endFrame=z.loopEnd=-1;}lsfx::instrument::clampFrames(z,p().samples[size_t(z.sample)],p().format);snapshot();p().zones[size_t(zoneIndex)]=z;changed();say(zoneCell,zoneText());}
    bool handle(const juce::KeyPress& input,juce::Component* origin){if(chooser||exportDepthMenuOpen)return false;
        auto k=input;
        if(!busy&&!confirmAction&&!sourcePicking&&!picking){
            // Native text editing is never routed through zone copy/undo shortcuts.
            const auto chord=lsfx::shortcuts::fromKey(input);
            if(origin==&name&&chord.mods==0&&(chord.code==juce::KeyPress::backspaceKey||chord.code==juce::KeyPress::deleteKey||chord.code==juce::KeyPress::insertKey||chord.code==juce::KeyPress::spaceKey))return false;
            if(origin==&name&&(chord.mods==lsfx::shortcuts::ctrl||chord.mods==(lsfx::shortcuts::ctrl|lsfx::shortcuts::shift))&&juce::String("ACVXYZ").containsChar(juce::juce_wchar(chord.code)))return false;
            // Space is an action shortcut only on the sample and project program
            // controls. Elsewhere it remains native activation / cell readout.
            const bool auditionContext=origin==&sampleCell||origin==&projectProgram;
            const bool nativeSpace=!auditionContext&&chord==lsfx::shortcuts::Chord{juce::KeyPress::spaceKey,0};
            if(!nativeSpace){
                if(!auditionContext&&shortcuts.assigned(chord,2)==lsfx::shortcuts::indexOf("auditionOrLoad"))return true;
                if(!shortcuts.translate(input,2,k))return true;
            }
        }
        const int key=k.getKeyCode();auto mods=k.getModifiers();const bool alt=mods.isAltDown(),ctrl=mods.isCtrlDown()||mods.isCommandDown(),shift=mods.isShiftDown();const int ch=juce::CharacterFunctions::toLowerCase(juce::juce_wchar(key));
        if(busy){if(cancellableExport&&key==juce::KeyPress::escapeKey){cancelExport.store(true);notify("Cancelling operation");}return true;}
        exportReturnPending=false;
        if(ctrl&&shift&&!alt&&ch=='c'){auto report=page==5&&lastEditorExportReport.isNotEmpty()?lastEditorExportReport:lastImportReport;if(report.isNotEmpty()){juce::SystemClipboard::copyTextToClipboard(report);notify("Editor report copied");return true;}}
        if(confirmAction){if(!alt&&!ctrl&&key==juce::KeyPress::escapeKey){finishConfirm(false);return true;}if(!alt&&!ctrl&&key==juce::KeyPress::tabKey){focus(origin==&cancelButton?static_cast<juce::Component&>(confirmButton):static_cast<juce::Component&>(cancelButton));return true;}if(!alt&&!ctrl&&(key==juce::KeyPress::returnKey||key==juce::KeyPress::spaceKey)){finishConfirm(origin==&confirmButton);return true;}return true;}
        if(sourcePicking){if(alt||ctrl)return true;if(key==juce::KeyPress::escapeKey){if(sourceFromDisk)skipLoadedSource();else showPage(0);return true;}if(key==juce::KeyPress::tabKey){if(shift&&!sourceFromDisk)showPage(0);else skipLoadedSource();return true;}if(key==juce::KeyPress::returnKey||key==juce::KeyPress::spaceKey){acceptLoadedSource();return true;}navigateLoadedSource(key);return true;}
        if(page>=2&&page<=4&&ctrl&&alt&&!shift&&ch=='k'){
            auto& mode=keyboardModes[size_t(page-2)];mode=!mode;static constexpr const char* ids[]={"zones","destination","source"};setKeyboardTheme(ids[page-2],mode);auto& target=page==2?static_cast<juce::Component&>(zoneCell):static_cast<juce::Component&>(modCell);focus(target);say(target,mode?"Keyboard":"Standard");return true;
        }
        if(!alt&&!ctrl){if(!shift&&key==juce::KeyPress::F1Key){showPage(0);return true;}if(!shift&&key==juce::KeyPress::F2Key){showPage(1);return true;}if(!shift&&key==juce::KeyPress::F3Key){showPage(2);return true;}if(!shift&&key==juce::KeyPress::F4Key){showPage(3);return true;}if(!shift&&key==juce::KeyPress::F5Key){showPage(4);return true;}if(!shift&&key==juce::KeyPress::F6Key){showPage(5);return true;}if(key==juce::KeyPress::escapeKey){if(picking)showPage(1);else closeEditor();return true;}}
        if(ctrl&&!alt&&key==juce::KeyPress::tabKey){showPage((page+(shift?5:1))%6);return true;}
        if(ctrl&&!alt&&!shift&&key==juce::KeyPress::returnKey){panicAction();return true;}
        if(ctrl&&!alt&&ch=='s'){save(shift);return true;}
        if(origin!=&name&&ctrl&&!alt&&(ch=='z'||(ch=='y'&&!shift))){history(ch=='y'||shift);return true;}
        if(alt&&!ctrl&&!shift&&ch=='i'){showPage(1);browseImport();return true;}
        const bool nav=key==juce::KeyPress::upKey||key==juce::KeyPress::downKey||key==juce::KeyPress::leftKey||key==juce::KeyPress::rightKey||key==juce::KeyPress::pageUpKey||key==juce::KeyPress::pageDownKey||key==juce::KeyPress::homeKey||key==juce::KeyPress::endKey;
        if(origin==&editBank||origin==&editProgram){
            const bool bank=origin==&editBank;
            if(!alt&&!ctrl&&(key==juce::KeyPress::returnKey||key==juce::KeyPress::spaceKey)){if(bank)focus(editProgram);else selectWorkingAddress(address(),1,&sampleCell);return true;}
            if(nav&&!alt&&!ctrl){navigateAddress(bank,key,false,true);return true;}
            if(!alt&&ctrl&&(key==juce::KeyPress::homeKey||key==juce::KeyPress::endKey)){navigateAddress(bank,key,true,true);return true;}
            if(nav&&(alt||ctrl))return true;
        }
        if(origin==&projectBank||origin==&projectProgram){if(!alt&&!ctrl&&key==juce::KeyPress::returnKey){if(origin==&projectBank)focus(projectProgram);else commitProgram();return true;}if(!alt&&!ctrl&&origin==&projectProgram&&key==juce::KeyPress::spaceKey){loadProgram();return true;}if(!alt&&!ctrl&&key==juce::KeyPress::deleteKey){if(origin==&projectBank)removeBank();else removeProgram();return true;}if(nav&&!alt&&!ctrl){navigateAddress(origin==&projectBank,key);return true;}if(!alt&&ctrl&&(key==juce::KeyPress::homeKey||key==juce::KeyPress::endKey)){navigateAddress(origin==&projectBank,key,true);return true;}if(nav&&(alt||ctrl))return true;}
        // Intercept before the zone picker and existing Ctrl+arrow zone navigation.
        if((page==1||page==2)&&ctrl&&(key==juce::KeyPress::upKey||key==juce::KeyPress::downKey)&&((shift&&!alt)||(alt&&!shift))){
            moveProjectProgram(key==juce::KeyPress::upKey?-1:1,alt);return true;
        }
        if(picking&&origin==&zonePicker){if(!ctrl&&!alt&&(key==juce::KeyPress::returnKey||key==juce::KeyPress::spaceKey)){acceptZone();return true;}if(nav){int n=pickerIndex;if(key==juce::KeyPress::upKey)--n;else if(key==juce::KeyPress::downKey)++n;else if(key==juce::KeyPress::homeKey)n=0;else if(key==juce::KeyPress::endKey)n=int(pickerZones.size())-1;else if(key==juce::KeyPress::pageUpKey)n-=5;else if(key==juce::KeyPress::pageDownKey)n+=5;n=std::clamp(n,0,int(pickerZones.size())-1);if(n!=pickerIndex){pickerIndex=n;announcePicker();}return true;}if(key==juce::KeyPress::tabKey){showPage(1);return true;}return true;}
        if(page>=1&&page<5&&ctrl&&!alt&&(key==juce::KeyPress::upKey||key==juce::KeyPress::downKey)){moveZone(key==juce::KeyPress::upKey?-1:1,origin);return true;}
        if(origin==&format){if(!alt&&!ctrl&&(key==juce::KeyPress::returnKey||key==juce::KeyPress::spaceKey)){chooseLoadedSource();return true;}if(!alt&&!ctrl&&key==juce::KeyPress::downKey&&p().format==Format::sf2)toggleFormat();else if(!alt&&!ctrl&&key==juce::KeyPress::upKey&&p().format==Format::sfz)toggleFormat();if(nav||key==juce::KeyPress::spaceKey||key==juce::KeyPress::returnKey)return true;}
        if((origin==&sourceCell||origin==&modCell)&&!alt&&ctrl&&!shift&&key==juce::KeyPress::insertKey){addDefaultMods();return true;}
        if(origin==&sourceCell&&!alt&&!ctrl&&key==juce::KeyPress::insertKey){focus(modCell);addMod();return true;}
        if(origin==&sourceCell&&!alt&&!ctrl&&nav){if(key==juce::KeyPress::upKey||key==juce::KeyPress::downKey)changeSource(key==juce::KeyPress::upKey?-1:1);else if(key==juce::KeyPress::pageUpKey||key==juce::KeyPress::pageDownKey)changeSource(key==juce::KeyPress::pageUpKey?-10:10);else if(key==juce::KeyPress::homeKey||key==juce::KeyPress::endKey){int n=key==juce::KeyPress::homeKey?sources().front():sources().back();if(n!=modSource){modSource=n;modRow=0;updateAll();say(sourceCell,sourceCell.getButtonText());}}return true;}
        if(handleKeyboardGrid(key,alt,ctrl,shift,origin))return true;
        if(origin==&modCell){if(nav){editMod(key,alt,ctrl);return true;}if(!alt&&!ctrl&&key==juce::KeyPress::insertKey){addMod();return true;}if(!alt&&!ctrl&&key==juce::KeyPress::deleteKey){deleteMod();return true;}if(!alt&&!ctrl&&key==juce::KeyPress::backspaceKey){if(modColumn==1)editMod(key,true,false);return true;}if(!alt&&!ctrl&&(key==juce::KeyPress::returnKey||key==juce::KeyPress::spaceKey)){say(modCell,modText());return true;}}
        if(origin==&mappingMode&&!ctrl&&nav){changeMode(key==juce::KeyPress::upKey||key==juce::KeyPress::rightKey?1:-1);return true;}
        if(origin==&chromaticStart&&!ctrl&&nav){changeStart(key==juce::KeyPress::upKey||key==juce::KeyPress::rightKey?1:-1);return true;}
        if(origin==&sampleCell){if(!ctrl&&!alt&&key==juce::KeyPress::spaceKey){auditionSample();return true;}if(!alt&&nav){navigateSample(key,ctrl);return true;}if(!ctrl&&!alt&&key==juce::KeyPress::returnKey){enterSample();return true;}if(!ctrl&&!alt&&key==juce::KeyPress::deleteKey){deleteSample();return true;}if(!ctrl&&!alt&&key==juce::KeyPress::insertKey){addZone();return true;}}
        if(origin==&zoneCell){if(!ctrl&&!alt&&key==juce::KeyPress::backspaceKey){editZone(key);return true;}if(nav){if(alt&&!ctrl)editZone(key);else if(!alt)navigateZone(key,ctrl);return true;}if(ctrl&&!alt&&ch=='d'){duplicate();return true;}if(ctrl&&!alt&&ch=='c'){if(!p().zones.empty()){clipboard=p().zones[size_t(zoneIndex)];notify("Zone settings copied");}return true;}if(ctrl&&!alt&&ch=='v'){if(clipboard&&!p().zones.empty()){auto z=*clipboard;z.sample=p().zones[size_t(zoneIndex)].sample;if(p().format==Format::sf2&&z.loopMode==3)z.loopMode=0;lsfx::instrument::clampFrames(z,p().samples[size_t(z.sample)],p().format);snapshot();p().zones[size_t(zoneIndex)]=z;changed();say(zoneCell,zoneText());}return true;}if(!ctrl&&!alt&&key==juce::KeyPress::insertKey){addZone();return true;}if(!ctrl&&!alt&&key==juce::KeyPress::deleteKey){deleteCurrentZone();return true;}if(!ctrl&&!alt&&(key==juce::KeyPress::returnKey||key==juce::KeyPress::spaceKey)){say(zoneCell,zoneText());return true;}}
        if(!alt&&!ctrl&&key==juce::KeyPress::tabKey){std::vector<juce::Component*> controls;if(page==0)controls={&format,&editBank,&editProgram,&name,&newProject,&importInstrumentButton,&importLibraryButton,&importMapButton,&openProject,&newInstrument};else if(page==1)controls={&sampleCell,&importButton,&mappingMode,&chromaticStart,&removeSample,&addZoneButton};else if(page==2)controls={&zoneCell,&duplicateZone,&deleteZone};else if(page==3)controls={&modCell};else if(page==4)controls={&sourceCell,&modCell};else controls={&projectBank,&projectProgram,&saveButton,&saveAsButton,&exportButton,&exportSfzButton,&libraryInfoButton};controls.push_back(&closeButton);auto it=std::find(controls.begin(),controls.end(),origin);int i=it==controls.end()?0:int(it-controls.begin());focus(*controls[size_t((i+int(controls.size())+(shift?-1:1))%int(controls.size()))]);return true;}
        if(origin==&name&&!alt&&!ctrl&&key==juce::KeyPress::returnKey){showPage(1);return true;}
        if(origin==&name&&(key==juce::KeyPress::upKey||key==juce::KeyPress::downKey||key==juce::KeyPress::pageUpKey||key==juce::KeyPress::pageDownKey))return true;
        if(auto* b=dynamic_cast<Button*>(origin)){if(nav)return true;if(!alt&&!ctrl&&(key==juce::KeyPress::spaceKey||key==juce::KeyPress::returnKey)){b->triggerClick();return true;}}
        return false;
    }
    juce::File directory(){auto d=juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile("LSFX").getChildFile("Instruments");d.createDirectory();return d;}
    juce::String filename(){auto n=juce::File::createLegalFileName(lsfx::instrument::js(p().name)).trim();return n.isEmpty()||n=="."||n==".."?juce::String("New Instrument"):n;}
    void runJob(std::function<JobResult()> task,std::function<void(JobResult&&)> finish,const juce::String& text,bool exportReturn=false){if(busy)return;if(worker.joinable())worker.join();busy=true;if(exportReturn)returnFromExport(text);else notify(text);juce::Component::SafePointer<InstrumentEditorPanel> safe(this);
        try{worker=std::thread([safe,task=std::move(task),finish=std::move(finish),exportReturn]() mutable {JobResult r;bool ok=false;try{r=task();ok=true;}catch(const lsfx::sfzexport::NoSampleRegions& e){r.importFailureReport=juce::String::fromUTF8(e.what());r.message="Instrument editor: No playable sampled regions remain. Ctrl+Shift+C copies full report.";}catch(const std::bad_alloc&){r.message="Instrument editor: Not enough available RAM for this operation";}catch(const std::exception& e){r.message=juce::String("Instrument editor: ")+juce::String::fromUTF8(e.what());}catch(...){r.message="Instrument editor operation failed";}
            juce::MessageManager::callAsync([safe,ok,r=std::move(r),finish=std::move(finish),exportReturn]() mutable {if(auto* panel=safe.getComponent()){if(panel->worker.joinable())panel->worker.join();panel->busy=false;panel->cancellableExport=false;if(exportReturn&&ok&&r.splitNeeded){panel->exportReturnPending=false;panel->focus(panel->exportButton);finish(std::move(r));return;}if(exportReturn){panel->lastEditorExportReport=r.message+"\n"+r.exportReport;panel->updateAll();panel->returnFromExport(r.message+". Ctrl+Shift+C copies report.");}else{if(ok)finish(std::move(r));else{if(r.importFailureReport.isNotEmpty())panel->lastImportReport=r.importFailureReport;panel->notify(r.message);}panel->updateAll();panel->focusAfterDialog();}}});
        });}catch(...){busy=false;cancellableExport=false;if(exportReturn)returnFromExport("Cannot start instrument editor worker");else notify("Cannot start instrument editor worker");}
    }
    juce::String loadedChoiceText() const {
        if(sourceChoices.empty())return "No loaded programs";
        const auto& item=sourceChoices[size_t(sourceChoiceIndex)];auto text="Bank "+number3(item.bank)+", Program "+number3(item.program)+", "+item.name+", "+juce::File(item.path).getFileNameWithoutExtension();return text;
    }
    void announceLoadedChoice(){label(loadedPicker,loadedChoiceText());say(loadedPicker,loadedPicker.getButtonText());}
    void chooseLoadedSource(){
        sourceFromDisk=false;sourceChoices.clear();std::set<juce::String> seen;const bool wantSfz=p().format==Format::sfz;
        for(const auto& item:loadedSources){if(presetIsSfz(item)!=wantSfz)continue;if(wantSfz&&!seen.insert(playbackPath(item)).second){if(pack(item.bank,item.program)==currentSourceCode)for(auto& old:sourceChoices)if(playbackPath(old)==playbackPath(item)){old=item;break;}continue;}sourceChoices.push_back(item);}
        if(sourceChoices.empty()){focus(editBank);return;}
        sourceChoiceIndex=0;for(size_t i=0;i<sourceChoices.size();++i)if(pack(sourceChoices[i].bank,sourceChoices[i].program)==currentSourceCode){sourceChoiceIndex=int(i);break;}
        if(wantSfz&&sourceChoices.size()==1){acceptLoadedSource();return;}
        sourcePicking=true;for(auto* c:std::array<juce::Component*,10>{&format,&editBank,&editProgram,&name,&newProject,&importInstrumentButton,&importLibraryButton,&importMapButton,&openProject,&newInstrument})c->setVisible(false);loadedPicker.setVisible(true);resized();focus(loadedPicker);announceLoadedChoice();
    }
    void navigateLoadedSource(int key){if(sourceChoices.empty())return;int n=sourceChoiceIndex;const int last=int(sourceChoices.size())-1;const int bank=sourceChoices[size_t(n)].bank;
        if(key==juce::KeyPress::upKey)--n;else if(key==juce::KeyPress::downKey)++n;else if(key==juce::KeyPress::pageUpKey)n-=8;else if(key==juce::KeyPress::pageDownKey)n+=8;else if(key==juce::KeyPress::homeKey)n=0;else if(key==juce::KeyPress::endKey)n=last;
        else if(key==juce::KeyPress::rightKey){while(n<last&&sourceChoices[size_t(n)].bank==bank)++n;if(sourceChoices[size_t(n)].bank==bank)n=sourceChoiceIndex;}
        else if(key==juce::KeyPress::leftKey){while(n>0&&sourceChoices[size_t(n)].bank==bank)--n;if(sourceChoices[size_t(n)].bank==bank)n=sourceChoiceIndex;else{int previous=sourceChoices[size_t(n)].bank;while(n>0&&sourceChoices[size_t(n-1)].bank==previous)--n;}}
        n=std::clamp(n,0,last);if(n!=sourceChoiceIndex){sourceChoiceIndex=n;announceLoadedChoice();}}
    void skipLoadedSource(){showPage(0,false);auto& c=sourceFromDisk?static_cast<juce::Component&>(importInstrumentButton):static_cast<juce::Component&>(editBank);sourceFromDisk=false;focus(c);say(c,c.getTitle());}
    void acceptLoadedSource(){if(sourceChoices.empty()||busy)return;auto item=sourceChoices[size_t(sourceChoiceIndex)];const bool fromDisk=sourceFromDisk;sourceFromDisk=false;showPage(0);if(fromDisk)focus(importInstrumentButton);
        auto action=[this,item]{auto programs=draft.programs;runJob([item,programs=std::move(programs)]{JobResult job;auto imported=juce::File(item.path).hasFileExtension("lsfx-instrument")?lsfx::instrument::importProjectProgram(juce::File(item.path),item.sourceBank,item.sourceProgram):lsfx::instrument::importLoadedSource(juce::File(item.path),item.sourceBank,item.sourceProgram);auto pool=lsfx::instrument::packLibrary(imported.project,programs);for(size_t i=0;i<imported.project.samples.size();++i)imported.project.samples[i].bytes=pool.pool.samples[size_t(pool.refs[0][i])].bytes;job.project=std::move(imported.project);job.warnings=std::move(imported.warnings);return job;},[this,item](JobResult&& job){auto warnings=job.warnings;lastImportReport.clear();if(!warnings.empty()){lastImportReport=item.name+"\n";for(const auto& w:warnings)lastImportReport+=lsfx::instrument::js(w)+"\n";}auto install=[this,item,q=std::move(*job.project)]() mutable{snapshot();p()=std::move(q);draft.activeProgram=address();sampleIndex=zoneIndex=column=0;syncSample();name.setText(lsfx::instrument::js(p().name),false);changed();showPage(1);notify("Imported "+item.name+", "+juce::String(int(p().samples.size()))+" samples, "+juce::String(int(p().zones.size()))+" zones");};
            if(warnings.empty())install();else{juce::String summary="Import may change the original sound: ";int count=0;for(const auto& w:warnings){if(count++>=5)break;summary+=lsfx::instrument::js(w)+". ";}if(warnings.size()>5)summary+=juce::String(int(warnings.size()-5))+" more limitations. ";askConfirm(summary+"Ctrl+Shift+C copies full report. Import editable copy?",std::move(install));}},"Importing "+item.name);};
        if(!p().samples.empty()||!p().zones.empty())askConfirm("Replace working instrument? Saved programs and playback map remain unchanged",action);else action();
    }
    void browseSourceInstrument(){
        if(busy||chooser)return;
        focus(importInstrumentButton);
        chooser=std::make_unique<juce::FileChooser>("Import instrument into current editor slot",recalledDirectory("editorSourceLibraryDirectory",directory()),"*.sf2;*.sfz;*.gig;*.td0;*.img;*.akai;*.ima;*.dsk;*.raw;*.flp;*.fdd;*.disk;*.bin;*.dd;*.hd;*.out;*.edm",true,false,this);
        juce::Component::SafePointer<InstrumentEditorPanel> safe(this);
        chooser->launchAsync(juce::FileBrowserComponent::openMode|juce::FileBrowserComponent::canSelectFiles,[safe](const juce::FileChooser& fc){
            const auto f=fc.getResult();juce::MessageManager::callAsync([safe,f]{if(auto* e=safe.getComponent()){
                e->chooser.reset();e->lastFocus=e->importInstrumentButton.getExplicitFocusOrder();e->focusAfterDialog();if(f==juce::File{})return;
                rememberDirectory("editorSourceLibraryDirectory",f);
                e->runJob([f]{JobResult job;
                    if(f.hasFileExtension("sfz")){job.choices.push_back({0,0,f.getFileNameWithoutExtension(),f.getFullPathName(),0,0});}
                    else if(f.hasFileExtension("gig;td0;img;akai;ima;dsk;raw;flp;fdd;disk;bin;dd;hd;out;edm")){for(const auto& item:lsfx::instrument::legacyCatalog(lsfx::instrument::pathOf(f)))job.choices.push_back({item.first.first,item.first.second,lsfx::instrument::js(item.second),f.getFullPathName(),item.first.first,item.first.second});}
                    else {lsfx::sf2export::Source src(lsfx::instrument::pathOf(f));for(const auto& item:src.presets){
                        const auto bank=item.first.first,program=item.first.second;if(bank<0||bank>128||program<0||program>127)continue;
                        auto name=lsfx::instrument::sf2Name(src.ph,item.second*38);if(name.empty())name="Unnamed program";
                        job.choices.push_back({bank,program,lsfx::instrument::js(name),f.getFullPathName(),bank,program});}}
                    lsfx::instrument::require(!job.choices.empty(),"No editable programs in source");return job;
                },[e,f](JobResult&& job){e->sourceChoices=std::move(job.choices);e->sourceChoiceIndex=0;e->sourceFromDisk=true;
                    if(f.hasFileExtension("sfz")){e->acceptLoadedSource();return;}
                    e->sourcePicking=true;for(auto* c:std::array<juce::Component*,9>{&e->format,&e->editBank,&e->editProgram,&e->name,&e->newProject,&e->importInstrumentButton,&e->importLibraryButton,&e->openProject,&e->newInstrument})c->setVisible(false);e->loadedPicker.setVisible(true);e->resized();e->focus(e->loadedPicker);e->announceLoadedChoice();
                },"Reading source programs");
            }});
        });
    }
    void installSourceLibrary(Project work,lsfx::instrument::Library programs,std::optional<lsfx::instrument::Address> active={},bool mapImport=false){
        const bool sf2=work.format==Format::sf2||mapImport;const auto first=active.value_or(programs.begin()->first);const auto count=programs.size();
        lsfx::instrument::startNewProject(draft);draft.project=std::move(work);draft.programs=std::move(programs);draft.dirty=true;
        const auto& pos=draft.position;sampleIndex=pos.sample;zoneIndex=pos.zone;column=pos.parameter;modeIndex=pos.mode;startNote=pos.start;stepIndex=pos.step;modSource=pos.modSource;modRow=pos.modRow;modColumn=pos.modColumn;
        pickerZones.clear();pickerIndex=0;sourceChoices.clear();sourceChoiceIndex=0;bankIndex=first.first;programIndex=first.second;draft.activeProgram=first;
        name.setText(lsfx::instrument::js(p().name),false);refreshPreview();showPage(sf2?5:1,false);updateProgramList();
        if(sf2){focus(projectProgram);notify("Imported "+juce::String(int(count))+" programs. "+projectBank.getText()+", "+projectProgram.getText()+". Space edits selected program. Samples edits the current instrument");}
        else{focus(sampleCell);notify("SFZ imported into Bank 000, Program 000. "+sampleText());}
    }
    void importCurrentMap(){
        if(busy||chooser)return;if(loadedSources.empty()){notify("The playback map is empty");return;}
        auto action=[this]{std::vector<lsfx::sf2export::Entry> entries;for(const auto& item:loadedSources)entries.push_back({lsfx::instrument::pathOf(juce::File(item.path)),item.sourceBank,item.sourceProgram,item.bank,item.program});
            std::optional<lsfx::instrument::Address> preferred;if(auto* current=findPreset(loadedSources,currentSourceCode))preferred=lsfx::instrument::Address{current->bank,current->program};
            cancelExport.store(false);cancellableExport=true;auto* cancel=&cancelExport;runJob([entries=std::move(entries),preferred,cancel]{JobResult r;auto imported=lsfx::instrument::importMappedLibrary(entries,preferred,cancel);lsfx::sf2export::checkCancel(cancel);r.activeAddress=preferred&&imported.programs.count(*preferred)?*preferred:imported.programs.begin()->first;r.project=std::move(imported.project);r.programs=std::move(imported.programs);r.warnings=std::move(imported.warnings);r.message="Imported "+juce::String(int(r.programs->size()))+" mapped programs; "+juce::String(int(entries.size()-r.programs->size()))+" omitted";return r;},[this](JobResult&& r){
                lastEditorExportReport.clear();lastImportReport=r.message+"\n";for(const auto& w:r.warnings)lastImportReport+=lsfx::instrument::js(w)+"\n";
                auto install=[this,work=std::move(*r.project),programs=std::move(*r.programs),addr=*r.activeAddress,summary=r.message]() mutable {installSourceLibrary(std::move(work),std::move(programs),addr,true);notify(summary+". "+projectBank.getText()+", "+projectProgram.getText()+". Ctrl Shift C copies report");};
                if(r.warnings.empty())install();else askConfirm(r.message+". Import may approximate unsupported features. Ctrl Shift C copies full report. Import editable map?",std::move(install));
            },"Importing current LSFX map");};
        if(!p().samples.empty()||!p().zones.empty()||!draft.programs.empty()||draft.savedFile!=juce::File{}||draft.dirty)askConfirm("Replace current editor project with playback map? Saved files and playback map remain unchanged",std::move(action));else action();
    }
    void browseSourceLibrary(){
        if(busy||chooser)return;
        auto choose=[this]{
            focus(importLibraryButton);
            chooser=std::make_unique<juce::FileChooser>("Import entire SF2, SFZ, GIG, Akai or Roland into editor project",recalledDirectory("editorSourceLibraryDirectory",directory()),"*.sf2;*.sfz;*.gig;*.td0;*.img;*.akai;*.ima;*.dsk;*.raw;*.flp;*.fdd;*.disk;*.bin;*.dd;*.hd;*.out;*.edm",true,false,this);
            juce::Component::SafePointer<InstrumentEditorPanel> safe(this);
            chooser->launchAsync(juce::FileBrowserComponent::openMode|juce::FileBrowserComponent::canSelectFiles,[safe](const juce::FileChooser& fc){
                const auto f=fc.getResult();juce::MessageManager::callAsync([safe,f]{if(auto* e=safe.getComponent()){
                    e->chooser.reset();e->lastFocus=e->importLibraryButton.getExplicitFocusOrder();e->focusAfterDialog();if(f==juce::File{})return;
                    rememberDirectory("editorSourceLibraryDirectory",f);
                    e->runJob([f]{auto imported=lsfx::instrument::importSourceLibrary(f);JobResult result;result.project=std::move(imported.project);result.programs=std::move(imported.programs);result.warnings=std::move(imported.warnings);return result;},[e](JobResult&& result){
                        auto warnings=std::move(result.warnings);e->lastImportReport.clear();for(const auto& w:warnings)e->lastImportReport+=lsfx::instrument::js(w)+"\n";auto install=[e,work=std::move(*result.project),programs=std::move(*result.programs)]() mutable{e->installSourceLibrary(std::move(work),std::move(programs));};
                        if(warnings.empty())install();else{juce::String summary="Import may change the original sound: ";int n=0;for(const auto& w:warnings){if(n++>=5)break;summary+=lsfx::instrument::js(w)+". ";}if(warnings.size()>5)summary+=juce::String(int(warnings.size()-5))+" more limitations. ";e->askConfirm(summary+"Ctrl+Shift+C copies full report. Import entire editable library?",std::move(install));}
                    },"Importing source library into RAM");
                }});
            });
        };
        if(!p().samples.empty()||!p().zones.empty()||!draft.programs.empty()||draft.savedFile!=juce::File{}||draft.dirty)askConfirm("Replace current editor project with imported library? Saved files remain unchanged",choose);else choose();
    }
    void browseImport(){if(busy||chooser)return;chooser=std::make_unique<juce::FileChooser>("Import audio samples",recalledDirectory("editorSampleDirectory",directory()),"*.wav;*.aif;*.aiff;*.flac",true,false,this);juce::Component::SafePointer<InstrumentEditorPanel> safe(this);chooser->launchAsync(juce::FileBrowserComponent::openMode|juce::FileBrowserComponent::canSelectFiles|juce::FileBrowserComponent::canSelectMultipleItems,[safe](const juce::FileChooser& fc){if(auto* e=safe.getComponent()){auto files=fc.getResults();e->chooser.reset();if(files.isEmpty()){e->focusAfterDialog();return;}rememberDirectory("editorSampleDirectory",files[0]);auto copy=e->p();auto programs=e->draft.programs;auto mode=Mapping(e->modeIndex);int start=e->startNote;e->runJob([copy=std::move(copy),programs=std::move(programs),files,mode,start]() mutable {juce::AudioFormatManager formats;formats.registerBasicFormats();std::vector<int> ids;for(const auto& f:files)ids.push_back(copy.addSample(lsfx::instrument::importSample(formats,f)));copy.addZones(ids,mode,start);auto pool=lsfx::instrument::packLibrary(copy,programs);for(size_t i=0;i<copy.samples.size();++i)copy.samples[i].bytes=pool.pool.samples[size_t(pool.refs[0][i])].bytes;JobResult r;r.message=juce::String(int(ids.size()))+" mapping zones imported";r.project=std::move(copy);return r;},[e](JobResult&& r){e->snapshot();e->p()=std::move(*r.project);e->zoneIndex=int(e->p().zones.size())-1;e->syncSample();e->changed();e->notify(r.message);},"Importing audio samples");}});}
    void browseOpen(){if(busy||chooser)return;if(draft.dirty&&(!p().samples.empty()||!draft.programs.empty()||draft.savedFile!=juce::File{})){notify("Save current project before opening another");return;}chooser=std::make_unique<juce::FileChooser>("Open instrument project",recalledDirectory("editorOpenDirectory",directory()),"*.lsfx-instrument",true,false,this);juce::Component::SafePointer<InstrumentEditorPanel> safe(this);chooser->launchAsync(juce::FileBrowserComponent::openMode|juce::FileBrowserComponent::canSelectFiles,[safe](const juce::FileChooser& fc){if(auto* e=safe.getComponent()){auto f=fc.getResult();e->chooser.reset();if(f==juce::File{}){e->focusAfterDialog();return;}rememberDirectory("editorOpenDirectory",f);e->runJob([f]{JobResult r;auto bundle=lsfx::instrument::openLibraryProject(f);r.project=std::move(bundle.draft);r.programs=std::move(bundle.programs);r.activeAddress=bundle.activeAddress;r.file=f;r.message="Instrument project opened";return r;},[e](JobResult&& r){e->p()=std::move(*r.project);e->draft.programs=std::move(*r.programs);e->bankIndex=e->programIndex=0;e->draft.activeProgram=r.activeAddress?r.activeAddress:lsfx::instrument::matchingProgram(e->draft.programs,e->p(),{0,0});if(e->draft.activeProgram){e->bankIndex=e->draft.activeProgram->first;e->programIndex=e->draft.activeProgram->second;}e->draft.savedFile=r.file;e->draft.dirty=false;e->undo.clear();e->redo.clear();e->clipboard.reset();e->sampleIndex=e->zoneIndex=e->column=0;e->syncSample();e->name.setText(lsfx::instrument::js(e->p().name),false);e->updateAll();e->refreshPreview();e->notify(r.message+", "+juce::String(int(e->draft.programs.size()))+" saved programs");},"Opening instrument project");}});}
    void save(bool as){if(busy||chooser)return;if(!as&&draft.savedFile!=juce::File{}){saveTo(draft.savedFile,true);return;}chooser=std::make_unique<juce::FileChooser>("Save instrument project",recalledDirectory("editorSaveDirectory",directory()).getChildFile(filename()+".lsfx-instrument"),"*.lsfx-instrument",true,false,this);juce::Component::SafePointer<InstrumentEditorPanel> safe(this);chooser->launchAsync(juce::FileBrowserComponent::saveMode|juce::FileBrowserComponent::canSelectFiles,[safe](const juce::FileChooser& fc){if(auto* e=safe.getComponent()){auto f=fc.getResult();e->chooser.reset();if(f==juce::File{}){e->focusAfterDialog();return;}rememberDirectory("editorSaveDirectory",f);e->saveTo(f.withFileExtension("lsfx-instrument"),false);}});}
    void saveTo(const juce::File& file,bool replace){auto copy=p();auto programs=draft.programs;auto active=draft.activeProgram.value_or(address());runJob([copy=std::move(copy),programs=std::move(programs),file,replace,active]{lsfx::instrument::saveProject(copy,file,replace,programs,false,active);JobResult r;r.file=file;r.message="Instrument project saved";return r;},[this](JobResult&& r){draft.savedFile=r.file;draft.dirty=false;notify(r.message);},"Compressing instrument project");}
    void chooseExportDepth(){
        if(busy||chooser||confirmAction||exportDepthMenuOpen||page!=5)return;
        exportReturnPending=false;exportIsSF2=true;focus(exportButton);
        exportDepthMenuOpen=true;
        juce::Component::SafePointer<InstrumentEditorPanel> safe(this);
        showSoundFontDepthMenu(exportButton,[safe](int id){if(auto* e=safe.getComponent()){
            e->exportDepthMenuOpen=false;
            if(e->page!=5||!e->isShowing())return;
            if(id!=1&&id!=2){e->returnFromExport();return;}
            e->focus(e->exportButton);
            e->requestExport(true,id==1);
        }});
    }
    void showLibraryInfo(){auto work=p();auto programs=draft.programs;runJob([work=std::move(work),programs=std::move(programs)]{JobResult r;r.message=lsfx::instrument::projectLibraryInfo(work,programs);return r;},[this](JobResult&& r){lastEditorExportReport=r.message;notify(r.message+". Ctrl Shift C copies report");},"Reading library information");}
    void requestExport(bool sf2,bool highResolution=true){
        if(busy||chooser)return;
        if(sf2&&draft.programs.empty()){notify("Save at least one program in F6 first");return;}
        if(!sf2&&p().zones.empty()){notify("The current instrument has no zones");return;}
        const bool conversion=sf2?std::any_of(draft.programs.begin(),draft.programs.end(),[](const auto& item){return item.second.format==Format::sfz;}):p().format==Format::sf2;
        if(conversion)askConfirm(sf2?"Convert SFZ programs to SF2 using the main export converter? Unsupported articulations, regions and modulation may be approximated or omitted. Project stays unchanged":"Convert current SF2 instrument to SFZ? Native generators, envelopes and MIDI modulators may be approximated or omitted. Project stays unchanged",[this,sf2,highResolution]{exportFile(sf2,highResolution);});
        else exportFile(sf2,highResolution);
    }
    void exportFile(bool sf2,bool highResolution){
        if(busy||chooser)return;const auto ext=sf2?".sf2":".sfz";exportIsSF2=sf2;
        exportReturnPending=false;
        chooser=std::make_unique<juce::FileChooser>(sf2?(highResolution?"Export saved SF2 library (24 bit)":"Export saved SF2 library (16 bit)"):"Export current instrument as SFZ",recalledDirectory(sf2?"editorExportSF2Directory":"editorExportSFZDirectory",directory()).getChildFile(filename()+ext),juce::String("*")+ext,true,false,this);
        juce::Component::SafePointer<InstrumentEditorPanel> safe(this);
        const int flags=juce::FileBrowserComponent::saveMode|juce::FileBrowserComponent::canSelectFiles|(sf2?juce::FileBrowserComponent::warnAboutOverwriting:0);
        chooser->launchAsync(flags,[safe,sf2,highResolution](const juce::FileChooser& fc){
            const auto file=fc.getResult();
            juce::MessageManager::callAsync([safe,sf2,file,highResolution]{if(auto* e=safe.getComponent()){
                e->chooser.reset();if(file==juce::File{}){e->returnFromExport();return;}
                if(sf2&&!file.hasFileExtension("sf2")){e->returnFromExport("Please choose a filename ending in .sf2. Nothing was exported.");return;}
                const auto f=sf2?file:file.withFileExtension("sfz");const bool replaceConfirmedSF2=sf2&&f.existsAsFile();auto copy=e->p();auto programs=e->draft.programs;
                rememberDirectory(sf2?"editorExportSF2Directory":"editorExportSFZDirectory",f);
                e->cancelExport.store(false);e->cancellableExport=sf2;auto* cancel=&e->cancelExport;e->runJob([copy=std::move(copy),programs=std::move(programs),f,replaceConfirmedSF2,sf2,highResolution,cancel]{JobResult r;
                    if(sf2){lsfx::sfzexport::Report report;try{r.file=lsfx::instrument::exportLibrary(copy,programs,f,replaceConfirmedSF2,&report,highResolution,cancel);}catch(const std::exception& ex){if(!lsfx::sf2export::isCapacityError(ex.what()))throw;r.splitNeeded=true;r.message=juce::String::fromUTF8(ex.what());return r;}r.message="Exported "+juce::String(int(programs.size()))+" programs, "+juce::String(report.bits)+" bit: "+r.file.getFileName();r.message+=". Selected PCM frames "+juce::String(juce::int64(report.selectedFrames))+", stored frames including guards "+juce::String(juce::int64(report.storedFrames));if(report.skipped)r.message+=", "+juce::String(int(report.skipped))+" regions omitted";int n=0;for(const auto& w:report.warnings){if(n++>=5)break;r.message+=". "+lsfx::instrument::js(w);}if(report.warnings.size()>5)r.message+=". More conversion limitations";r.exportReport="Destination: "+r.file.getFullPathName()+"\nOutput bytes: "+juce::String(r.file.getSize())+"; bits: "+juce::String(report.bits)+"\nSource sample file bytes: "+juce::String(juce::int64(report.sourceBytes))+". Input bit depths:";for(int bits:report.inputDepths)r.exportReport+=" "+juce::String(bits);r.exportReport+="\nFull referenced channel frames (per region): "+juce::String(juce::int64(report.referencedFrames))+"; selected frames: "+juce::String(juce::int64(report.selectedFrames))+"; stored audio frames excluding guards: "+juce::String(juce::int64(report.storedFrames-report.guardFrames))+".\n";for(const auto& w:report.warnings)r.exportReport+=lsfx::instrument::js(w)+"\n";}
                    else{r.file=lsfx::instrument::exportInstrument(copy,f);r.message="Exported current instrument: "+r.file.getFileName();}
                    return r;},[e,f,highResolution](JobResult&& r){e->askConfirm("SoundFont capacity exceeded: "+r.message+". Split the library into multiple SF2 files and a linked LSFX preset?",[e,f,highResolution]{auto work=e->p();auto library=e->draft.programs;e->cancelExport.store(false);e->cancellableExport=true;auto* cancel=&e->cancelExport;e->runJob([work=std::move(work),library=std::move(library),f,highResolution,cancel]{JobResult result;lsfx::sfzexport::Report report;auto split=lsfx::instrument::exportSplitLibrary(work,library,f,highResolution,&report,cancel);result.message="Exported "+juce::String(int(library.size()))+" programs in "+juce::String(int(split.parts))+" SoundFonts. Open "+split.map.getFileName()+" to load the full map";result.exportReport="Split map: "+split.map.getFullPathName()+"; total bytes: "+juce::String(juce::int64(split.bytes))+"; omitted regions: "+juce::String(juce::int64(report.skipped));for(const auto& w:report.warnings)result.exportReport+="\n"+lsfx::instrument::js(w);return result;},[](JobResult&&){},"Exporting split library",true);});},sf2?"Exporting saved programs":"Exporting current instrument",true);
            }});
        });
    }
    static juce::String number3(int n){return juce::String(n).paddedLeft('0',3);}
    lsfx::instrument::Address address()const{return {bankIndex,programIndex};}
    juce::String programText(int i)const{auto it=draft.programs.find({bankIndex,i});return "Program "+number3(i)+", "+(it==draft.programs.end()?juce::String("Empty"):lsfx::instrument::js(it->second.name)+(it->second.format==Format::sf2?", SF2":", SFZ"));}
    void updateProgramList(){
        std::array<int,129> counts{};for(const auto& item:draft.programs)++counts[size_t(item.first.first)];
        for(int i=0;i<=128;++i){auto text="Bank "+number3(i)+", "+(counts[size_t(i)]?juce::String(counts[size_t(i)])+" programs":juce::String("Empty"));for(auto* c:{&editBank,&projectBank})if(c->getItemText(i)!=text)c->changeItemText(i+1,text);}
        for(auto* c:{&editBank,&projectBank})c->setSelectedId(bankIndex+1,juce::dontSendNotification);
        for(int i=0;i<128;++i){auto text=programText(i);for(auto* c:{&editProgram,&projectProgram}){if(c->getNumItems()<=i)c->addItem(text,i+1);else if(c->getItemText(i)!=text)c->changeItemText(i+1,text);}}
        for(auto* c:{&editProgram,&projectProgram})c->setSelectedId(programIndex+1,juce::dontSendNotification);
    }
    void navigateAddress(bool bank,int key,bool whole=false,bool edit=false){const int index=bank?bankIndex:programIndex;lsfx::GridMove move;if(key==juce::KeyPress::upKey)move=lsfx::GridMove::up;else if(key==juce::KeyPress::downKey)move=lsfx::GridMove::down;else if(key==juce::KeyPress::leftKey)move=lsfx::GridMove::left;else if(key==juce::KeyPress::rightKey)move=lsfx::GridMove::right;else if(key==juce::KeyPress::pageUpKey)move=lsfx::GridMove::pageUp;else if(key==juce::KeyPress::pageDownKey)move=lsfx::GridMove::pageDown;else if(key==juce::KeyPress::homeKey)move=lsfx::GridMove::home;else if(key==juce::KeyPress::endKey)move=lsfx::GridMove::end;else return;const int n=lsfx::gridDestination(index,bank?129:128,lsfx::locationGridRows,move,whole);if(n==index)return;
        if(edit){auto dest=address();(bank?dest.first:dest.second)=n;selectWorkingAddress(dest,0,bank?&editBank:&editProgram);return;}
        (bank?bankIndex:programIndex)=n;updateProgramList();auto& c=bank?projectBank:projectProgram;say(c,c.getText());
    }
    void askConfirm(const juce::String& text,std::function<void()> action){confirmOrigin=juce::Component::getCurrentlyFocusedComponent();if(!confirmOrigin||!isParentOf(confirmOrigin))confirmOrigin=rememberedControl();confirmAction=std::move(action);for(int i=0;i<getNumChildComponents();++i){auto* c=getChildComponent(i);if(c!=&message&&c!=&details)c->setVisible(false);}confirmButton.setVisible(true);cancelButton.setVisible(true);label(confirmButton,"Confirm: "+text);label(cancelButton,"Cancel: "+text);resized();focus(cancelButton);notify(text+". Cancel selected");}
    void finishConfirm(bool yes){auto action=std::move(confirmAction);confirmAction={};confirmButton.setVisible(false);cancelButton.setVisible(false);closeButton.setVisible(true);showPage(page,false);if(confirmOrigin&&confirmOrigin->isVisible())focus(*confirmOrigin);else focus(primary());confirmOrigin=nullptr;if(yes&&action)action();}
    void commitProgram(){if(p().zones.empty()){notify("Import audio samples and create mapping zones first");return;}auto addr=address();auto perform=[this,addr]{try{lsfx::instrument::storeProgram(draft.programs,p(),addr,true);draft.activeProgram=addr;draft.dirty=true;pruneHistory();updateAll();focus(projectProgram);say(projectProgram,"Saved Bank "+number3(addr.first)+", "+programText(addr.second));}catch(const std::exception& e){notify(juce::String::fromUTF8(e.what()));}};if(draft.programs.count(addr))askConfirm("Replace Bank "+number3(addr.first)+", "+programText(addr.second)+"?",perform);else perform();}
    void resetWork(Project next){p()=std::move(next);draft.activeProgram.reset();draft.dirty=true;undo.clear();redo.clear();clipboard.reset();sampleIndex=zoneIndex=column=0;name.setText(lsfx::instrument::js(p().name),false);updateAll();refreshPreview();}
    void newWork(){auto action=[this]{Project next;next.format=p().format;resetWork(std::move(next));draft.activeProgram=address();showPage(0);focus(name);say(name,"New instrument name");};if(!p().zones.empty()||!p().samples.empty())askConfirm("Replace the working instrument? Saved programs remain unchanged",action);else action();}
    void loadProgram(){auto it=draft.programs.find(address());if(it==draft.programs.end()){notify("Empty program");return;}auto q=it->second;auto action=[this,addr=it->first,q=std::move(q)]() mutable{resetWork(std::move(q));draft.activeProgram=addr;showPage(2);};if(!p().samples.empty())askConfirm("Load selected program into editor? Saved programs remain unchanged",std::move(action));else action();}
    void selectWorkingAddress(lsfx::instrument::Address dest,int keepPage,juce::Component* targetFocus=nullptr){
        using namespace lsfx::instrument;
        const auto active=draft.activeProgram?draft.activeProgram:matchingProgram(draft.programs,p(),address());
        const int keepColumn=column;const auto beforeParams=parameters();const auto keepMember=beforeParams[size_t(std::clamp(column,0,int(beforeParams.size())-1))]->member;
        // Enter on the current F1 slot opens F2 without losing its working edits.
        if(active&&*active==dest){bankIndex=dest.first;programIndex=dest.second;draft.activeProgram=dest;showPage(keepPage,false);updateProgramList();auto& c=targetFocus?*targetFocus:primary();focus(c);notify(keepPage==1?sampleText():keepPage==2?zoneText():&c==&editBank?editBank.getText():editProgram.getText());return;}
        auto action=[this,dest,keepPage,keepColumn,keepMember,targetFocus]{
            bankIndex=dest.first;programIndex=dest.second;
            resetWork(workingProgramAt(draft.programs,dest,p().format));draft.activeProgram=dest;
            if(keepPage==2){const auto nextParams=parameters();auto it=std::find_if(nextParams.begin(),nextParams.end(),[keepMember](const auto* param){return param->member==keepMember;});column=it==nextParams.end()?std::min(keepColumn,int(nextParams.size())-1):int(it-nextParams.begin());}
            syncSample();pickerZones.clear();pickerIndex=0;modRow=0;modColumn=0;
            showPage(keepPage,false);updateProgramList();auto& c=targetFocus?*targetFocus:primary();focus(c);
            if(page==0)notify(editBank.getText()+", "+editProgram.getText()+", "+format.getButtonText());
            else notify("Bank "+number3(bankIndex)+", "+programText(programIndex)+", "+(page==1?sampleText():zoneContext()+", "+zoneText()));
        };
        const auto stored=active?draft.programs.find(*active):draft.programs.end();
        Project empty;empty.format=p().format;
        const bool clean=stored!=draft.programs.end()?sameEditableProgram(p(),stored->second):sameEditableProgram(p(),empty);
        // A detached draft (e.g. a single source imported into F2) may be assigned
        // to the current empty address without discarding it when opening F2.
        if(!active&&dest==address()&&keepPage==1&&page==0&&draft.programs.find(dest)==draft.programs.end()){
            draft.activeProgram=dest;showPage(1,false);focus(sampleCell);notify(sampleText());return;
        }
        if(!clean)askConfirm("Leave current instrument without storing its edits in F6? Saved programs remain unchanged",std::move(action));else action();
    }
    void moveProjectProgram(int direction,bool bank){
        using namespace lsfx::instrument;
        const auto active=draft.activeProgram?draft.activeProgram:matchingProgram(draft.programs,p(),address());
        const auto target=adjacentProgram(active.value_or(address()),direction,bank);
        if(target)selectWorkingAddress(*target,page);
    }
    void removeSlots(bool bank){
        using namespace lsfx::instrument;
        const auto addr=address();const auto count=librarySlotCount(draft.programs,addr,bank);if(!count)return;
        const bool clearWork=draft.activeProgram&&addressInSelection(*draft.activeProgram,addr,bank);
        auto text=bank?"Delete entire Bank "+number3(addr.first)+" ("+juce::String(int(count))+" programs)?":"Delete Bank "+number3(addr.first)+", "+programText(addr.second)+"?";
        if(clearWork)text+=" The working instrument in this selection will also be cleared.";
        askConfirm(text,[this,addr,bank,clearWork]{
            eraseLibrarySlots(draft.programs,addr,bank);
            if(clearWork){Project empty;empty.format=p().format;resetWork(std::move(empty));draft.activeProgram=address();}
            draft.dirty=true;pruneHistory();updateAll();auto& c=bank?projectBank:projectProgram;focus(c);say(c,c.getText());
        });
    }
    void removeProgram(){removeSlots(false);}
    void removeBank(){removeSlots(true);}

};
