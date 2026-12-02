// Exercise the real processor, not merely the independent native APIs.
#include "../Source/Plugin.cpp"
#include <iostream>
#include <stdexcept>

namespace {
void require(bool condition,const char* message) {
    if(!condition) throw std::runtime_error(message);
}
juce::File absolute(const char* path) {
    return juce::File::isAbsolutePath(path)?juce::File(path):juce::File::getCurrentWorkingDirectory().getChildFile(path);
}
void waitReady(Processor& p,bool expectedReady=true) {
    for(int i=0;i<1500;++i) {
        const auto v=p.getView();
        if(!v.loading) {
            std::cout<<v.status.toStdString()<<std::endl;
            require(v.ready==expectedReady,"unexpected loader result"); return;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }
    throw std::runtime_error("instrument loader timed out");
}
void setChoice(juce::AudioParameterChoice& p,int value) {
    p.setValueNotifyingHost(p.convertTo0to1(static_cast<float>(value)));
}
std::array<float,3> render(Processor& p,juce::MidiBuffer& midi,int blocks=24) {
    juce::AudioBuffer<float> b(p.getTotalNumOutputChannels(),256);
    require(b.getNumChannels()>=6,"output bus layout");
    std::array<float,3> peak{};
    for(int block=0;block<blocks;++block) {
        p.processBlock(b,midi);
        midi.clear();
        for(int ch=0;ch<b.getNumChannels();++ch) for(int n=0;n<b.getNumSamples();++n)
            require(std::isfinite(b.getSample(ch,n)),"nonfinite sample");
        for(int pair=0;pair<3;++pair) peak[pair]=(std::max)(peak[pair],(std::max)(b.getMagnitude(2*pair,0,256),b.getMagnitude(2*pair+1,0,256)));
    }
    return peak;
}
void setComp(Processor& p,int ch,int index,float value) {
    auto& parameter=p.compressorParameter(ch,index);
    parameter.setValueNotifyingHost(parameter.convertTo0to1(value));
}
// Exercise every host destination without enlarging the internal MIDI mixer.
void testAllSf2Outputs(const juce::File& source) {
    Processor p; p.prepareToPlay(48000,257);
    p.loadFile(source); waitReady(p);
    setChoice(p.effectsParameter(),0); setChoice(p.midiFXParameter(),0);
    require(p.getTotalNumOutputChannels()==128,"all 64 stereo buses enabled");
    juce::AudioBuffer<float> b(lsfx::monoOutputCount,257);
    juce::MidiBuffer midi;
    std::array<float,stereoBuses> peak{};
    auto measure=[&](int blocks) {
        peak.fill(0);
        for(int block=0;block<blocks;++block) {
            p.processBlock(b,midi); midi.clear();
            for(int pair=0;pair<stereoBuses;++pair) {
                for(int lr=0;lr<2;++lr) for(int n=0;n<b.getNumSamples();++n)
                    require(std::isfinite(b.getSample(pair*2+lr,n)),"nonfinite SF2 output");
                peak[pair]=(std::max)(peak[pair],(std::max)(b.getMagnitude(2*pair,0,257),b.getMagnitude(2*pair+1,0,257)));
            }
        }
    };
    // All notes stay held while moving across four batches of destinations.
    for(int ch=0;ch<16;++ch) midi.addEvent(juce::MidiMessage::noteOn(ch+1,60,juce::uint8(100)),ch);
    for(int first=1;first<stereoBuses;first+=16) {
        const int last=(std::min)(first+15,stereoBuses-1);
        for(int ch=0;ch<16;++ch) setChoice(p.routeParameter(ch),(std::min)(first+ch,last));
        measure(24);
        for(int pair=0;pair<stereoBuses;++pair) {
            if(pair>=first&&pair<=last) require(peak[pair]>1e-5f,"missing SF2 stereo pair");
            else require(peak[pair]<1e-5f,"duplicate SF2 audio on other bus");
        }
    }
    for(int ch=0;ch<16;++ch) setChoice(p.routeParameter(ch),lsfx::maxOutputRoute);
    measure(16);
    require(peak.back()>1e-5f,"shared last SF2 bus missing audio");
    for(int pair=0;pair<lsfx::maxOutputRoute;++pair) require(peak[pair]<1e-5f,"duplicate SF2 audio on other bus");
    juce::MemoryBlock state; p.getStateInformation(state);
    Processor restored; restored.prepareToPlay(48000,257); restored.setStateInformation(state.getData(),int(state.getSize()));waitReady(restored);
    for(int ch=0;ch<16;++ch) require(restored.routeParameter(ch).getIndex()==lsfx::maxOutputRoute,"high route not restored");
    std::cout<<"PASS: SF2 all 63 auxiliary stereo pairs and shared destination, high route state\n";
}
void testNoteRouting(const juce::File& source) {
    Processor p;p.prepareToPlay(48000,256);p.loadFile(source);waitReady(p);
    setChoice(p.effectsParameter(),0);setChoice(p.midiFXParameter(),0);
    // Exercise channel EQ with two independently routed notes on the same
    // channel. The filter histories must not bleed into another output.
    auto& eq=p.eqParameter(9,lsfx::eqLowGain);eq.setValueNotifyingHost(eq.convertTo0to1(-6.f));
    p.setNote(pack(128,0),36,{1,0,0,0});
    p.setNote(pack(128,0),38,{2,0,0,0});
    juce::MidiBuffer midi;
    midi.addEvent(juce::MidiMessage::noteOn(10,36,juce::uint8(100)),0);
    midi.addEvent(juce::MidiMessage::noteOn(10,38,juce::uint8(100)),1);
    auto peak=render(p,midi,24);
    require(peak[1]>1e-6f&&peak[2]>1e-6f&&peak[0]<1e-7f,"two drum notes from channel 10 routed separately");
    p.allOff();render(p,midi,8);
    midi.addEvent(juce::MidiMessage::noteOn(10,40,juce::uint8(100)),0);
    peak=render(p,midi,24);
    require(peak[0]>1e-6f&&peak[1]<1e-7f&&peak[2]<1e-7f,"unassigned note inherits main");
    juce::MemoryBlock state;p.getStateInformation(state);
    Processor restored;restored.prepareToPlay(48000,256);restored.setStateInformation(state.getData(),int(state.getSize()));waitReady(restored);
    midi.addEvent(juce::MidiMessage::noteOn(10,36,juce::uint8(100)),0);
    peak=render(restored,midi,24);
    require(peak[1]>1e-6f&&peak[0]<1e-7f&&peak[2]<1e-7f,"note route after state restore");
    std::cout<<"PASS: SF2 note routing on MIDI channel 10, inheritance and saved state\n";
}
void testLastSfzOutput(const juce::File& source) {
    Processor p; p.prepareToPlay(44100,256);p.loadFile(source);waitReady(p);
    setChoice(p.effectsParameter(),0);setChoice(p.midiFXParameter(),0);
    setChoice(p.routeParameter(0),lsfx::maxOutputRoute);
    juce::AudioBuffer<float> b(lsfx::monoOutputCount,256);juce::MidiBuffer midi;
    midi.addEvent(juce::MidiMessage::noteOn(1,60,juce::uint8(100)),0);
    float peak=0;
    for(int block=0;block<24;++block) {
        p.processBlock(b,midi);midi.clear();
        for(int ch=0;ch<lsfx::monoOutputCount-2;++ch) require(b.getMagnitude(ch,0,256)<1e-5f,"SFZ duplicate output");
        peak=(std::max)(peak,(std::max)(b.getMagnitude(126,0,256),b.getMagnitude(127,0,256)));
    }
    require(peak>1e-5f,"SFZ last output silent");
    std::cout<<"PASS: SFZ output 127/128 without leakage\n";
}
void testChannelCompression(const juce::File& source,bool sfz) {
    Processor p; p.prepareToPlay(44100,256);
    p.loadFile(source); waitReady(p);
    // Two MIDI channels with the same instrument. SFZ needs a second mapped address.
    if(sfz) {require(p.importSFZ(source,pack(0,3),1).wasOk(),"second SFZ address");waitReady(p);}
    setChoice(p.effectsParameter(),0); setChoice(p.midiFXParameter(),0);
    setChoice(p.routeParameter(0),1); setChoice(p.routeParameter(1),2);
    juce::MidiBuffer midi;
    midi.addEvent(juce::MidiMessage::noteOn(1,60,juce::uint8(100)),0);
    midi.addEvent(juce::MidiMessage::noteOn(2,60,juce::uint8(100)),0);
    render(p,midi,24);
    const auto dry=render(p,midi,16);
    require(dry[1]>1e-5f&&dry[2]>1e-5f&&dry[0]<1e-5f,"two dry channels on independent outputs");
    setComp(p,0,lsfx::compThreshold,-60); setComp(p,0,lsfx::compRatio,3);
    setComp(p,0,lsfx::compMakeup,0); setComp(p,0,lsfx::compMix,100);
    render(p,midi,24);
    const auto wet=render(p,midi,16);
    require(wet[1]<dry[1]*.6f&&wet[1]>1e-7f,"channel 1 compression applied before routing");
    require(wet[2]>dry[2]*.95f&&wet[2]<dry[2]*1.05f,"channel 2 unaffected by channel 1 compressor");
    require(wet[0]<1e-5f,"no leakage to Main");
    // Move the compressed channel without retriggering it. Send channel 2
    // to a different enabled bus so its tail cannot contaminate the reading.
    setChoice(p.routeParameter(1),3); setChoice(p.routeParameter(0),2);
    render(p,midi,8); const auto moved=render(p,midi,8);
    require(moved[1]<1e-5f&&moved[0]<1e-5f,"routing moved without duplicate");
    require(moved[2]>wet[1]*.85f&&moved[2]<wet[1]*1.15f,"compression follows new output");
    juce::MemoryBlock state; p.getStateInformation(state);
    Processor restored; restored.prepareToPlay(44100,256); restored.setStateInformation(state.getData(),int(state.getSize()));waitReady(restored);
    require(std::abs(restored.compressorValue(0,lsfx::compMix)-100)<.01f&&std::abs(restored.compressorValue(0,lsfx::compThreshold)+60)<.01f,"compressor state restored");
    require(restored.compressorValue(1,lsfx::compMix)==0,"other channel stays bypassed");
    restored.initializeInstance();waitReady(restored,false);
    require(restored.compressorValue(0,lsfx::compMix)==0,"initialize resets compressor");
    std::cout<<"PASS: "<<(sfz?"SFZ":"SF2 experimental")<<" channel compressor, routing move, independence, state\n";
}
// Two independent channels on separate buses, with a bell at the actual
// test tone frequency. Route moves, preset state, bypass and initialize.
void testChannelEQ(const juce::File& source,bool sfz) {
    Processor p;p.prepareToPlay(44100,256);p.loadFile(source);waitReady(p);
    if(sfz){require(p.importSFZ(source,pack(0,3),1).wasOk(),"second SFZ for EQ");waitReady(p);}
    setChoice(p.effectsParameter(),0);setChoice(p.midiFXParameter(),0);
    setChoice(p.routeParameter(0),1);setChoice(p.routeParameter(1),2);
    auto setEq=[](Processor& proc,int ch,int index,float v){auto& par=proc.eqParameter(ch,index);par.setValueNotifyingHost(par.convertTo0to1(v));};
    const float freq=sfz?440.f:345.f;
    setEq(p,0,lsfx::eqLowFreq,freq);setEq(p,0,lsfx::eqLowType,1);setEq(p,0,lsfx::eqLowQ,1);
    juce::MidiBuffer midi;midi.addEvent(juce::MidiMessage::noteOn(1,60,juce::uint8(100)),0);midi.addEvent(juce::MidiMessage::noteOn(2,60,juce::uint8(100)),0);
    render(p,midi,24);const auto dry=render(p,midi,8);
    require(dry[1]>1e-5f&&dry[2]>1e-5f,"two channels for EQ");
    setEq(p,0,lsfx::eqLowGain,-18);
    render(p,midi,16);const auto wet=render(p,midi,8);
    require(wet[1]<dry[1]*.35f&&wet[1]>1e-7f,"bell EQ applied before output routing");
    require(wet[2]>dry[2]*.94f&&wet[2]<dry[2]*1.06f,"EQ leaves other channel unaffected");
    require(wet[0]<1e-5f,"EQ no main leakage");
    setEq(p,0,lsfx::eqBypass,1);render(p,midi,8);const auto bypass=render(p,midi,8);
    require(bypass[1]>dry[1]*.94f&&bypass[1]<dry[1]*1.06f,"EQ bypass retains dry sound");
    setEq(p,0,lsfx::eqBypass,0);setChoice(p.routeParameter(1),3);setChoice(p.routeParameter(0),2);
    render(p,midi,8);const auto moved=render(p,midi,8);
    require(moved[1]<1e-5f&&moved[0]<1e-5f,"EQ follows new output without duplicate");
    require(moved[2]>wet[1]*.85f&&moved[2]<wet[1]*1.15f,"EQ retained after routing move");
    juce::MemoryBlock state;p.getStateInformation(state);
    Processor restored;restored.prepareToPlay(44100,256);restored.setStateInformation(state.getData(),int(state.getSize()));waitReady(restored);
    require(std::abs(restored.eqValue(0,lsfx::eqLowGain)+18)<.01f&&restored.eqValue(0,lsfx::eqLowType)==1&&restored.eqValue(1,lsfx::eqLowGain)==0,"EQ state persisted independently");
    restored.initializeInstance();waitReady(restored,false);require(restored.eqValue(0,lsfx::eqLowGain)==0&&restored.eqValue(0,lsfx::eqLowType)==0,"initialize resets EQ");
    std::cout<<"PASS: "<<(sfz?"SFZ":"SF2")<<" channel EQ, independence, routing, bypass and state\n";
}
// A filter envelope must move the replacement even when the channel knob is stationary.
void testSfzVoiceFilterEnvelope(const juce::File& original) {
    const auto file=original.getSiblingFile("lsfx-filter-envelope-smoke.sfz");
    require(file.replaceWithText(original.loadFileAsString()+" cutoff=60 fil_type=lpf_2p fileg_attack=0.25 fileg_depth=7200 fileg_decay=0.05 fileg_sustain=100 fileg_release=0.1\n"),"write filter-envelope fixture");
    for(int mode:{0,1,2}) {
        Processor p;p.prepareToPlay(44100,256);p.loadFile(file);waitReady(p);
        setChoice(p.effectsParameter(),0);setChoice(p.midiFXParameter(),0);
        setChoice(p.routeParameter(0),1);
        auto& type=p.synthFilterParameter(0,lsfx::synthFilterType);type.setValueNotifyingHost(type.convertTo0to1(float(mode)));
        juce::MidiBuffer midi;midi.addEvent(juce::MidiMessage::noteOn(1,60,juce::uint8(100)),0);
        const auto early=render(p,midi,4);
        render(p,midi,64);const auto late=render(p,midi,8);
        require(late[1]>1e-4f&&late[1]>early[1]*3.f,"native envelope must open selected voice LP");
        midi.addEvent(juce::MidiMessage::noteOff(1,60),0);render(p,midi,4);
    }
    file.deleteFile();
    std::cout<<"PASS: SFZ filter envelope drives native and both LJuno voice slopes\n";
}
// Optional LJuno filter must process only the chosen channel and retain its settings.
void testSynthFilter(const juce::File& source,bool sfz) {
    Processor p;p.prepareToPlay(44100,256);p.loadFile(source);waitReady(p);
    if(sfz){require(p.importSFZ(source,pack(0,3),1).wasOk(),"second SFZ for synth filter");waitReady(p);}
    setChoice(p.effectsParameter(),0);setChoice(p.midiFXParameter(),0);
    setChoice(p.routeParameter(0),1);setChoice(p.routeParameter(1),2);
    auto setFilter=[](Processor& proc,int ch,int index,float v){auto& par=proc.synthFilterParameter(ch,index);par.setValueNotifyingHost(par.convertTo0to1(v));};
    require(p.synthFilterValue(0,lsfx::synthFilterType)==0,"native filter by default");
    juce::MidiBuffer midi;midi.addEvent(juce::MidiMessage::noteOn(1,60,juce::uint8(100)),0);midi.addEvent(juce::MidiMessage::noteOn(2,60,juce::uint8(100)),0);
    render(p,midi,24);const auto dry=render(p,midi,8);
    require(dry[1]>1e-5f&&dry[2]>1e-5f,"two channels for synth filter");
    setFilter(p,0,lsfx::synthFilterCutoff,.11f);setFilter(p,0,lsfx::synthFilterType,1);
    render(p,midi,16);const auto low12=render(p,midi,8);
    require(low12[1]<dry[1]*.3f&&low12[1]>1e-8f,"LJuno 12 dB low pass");
    require(low12[2]>dry[2]*.94f&&low12[2]<dry[2]*1.06f,"synth filter independent channel");
    setFilter(p,0,lsfx::synthFilterType,2);render(p,midi,16);const auto low24=render(p,midi,8);
    require(low24[1]<low12[1]*.3f&&low24[0]<1e-5f,"LJuno 24 dB and no Main leakage");
    // For the unfiltered SFZ fixture, standard brightness must affect the replacement
    // without touching the other channel. SF2 may define its own CC74 modulation.
    if(sfz){
        setFilter(p,0,lsfx::synthFilterType,1);setFilter(p,0,lsfx::synthFilterCutoff,.59f);
        midi.addEvent(juce::MidiMessage::controllerEvent(1,74,64),0);render(p,midi,8);const auto open=render(p,midi,8);
        midi.addEvent(juce::MidiMessage::controllerEvent(1,74,0),0);render(p,midi,8);const auto closed=render(p,midi,8);
        require(closed[1]<open[1]*.4f&&closed[2]>open[2]*.94f&&closed[2]<open[2]*1.06f,"voice LP MIDI brightness and channel isolation");
        midi.addEvent(juce::MidiMessage::controllerEvent(1,74,64),0);render(p,midi,4);setFilter(p,0,lsfx::synthFilterCutoff,.11f);
    }
    setFilter(p,0,lsfx::synthFilterType,0);render(p,midi,8);const auto native=render(p,midi,8);
    require(native[1]>dry[1]*.94f&&native[1]<dry[1]*1.06f,"native filter bypass");
    setFilter(p,0,lsfx::synthFilterHpCutoff,100);
    render(p,midi,16);const auto hpOnly=render(p,midi,8);
    require(hpOnly[1]<native[1]*.3f&&hpOnly[2]>native[2]*.94f&&hpOnly[2]<native[2]*1.06f,"HP independent of native LP and other channels");
    setFilter(p,0,lsfx::synthFilterHpCutoff,0);setFilter(p,0,lsfx::synthFilterHpResonance,100);
    render(p,midi,8);const auto hpBypass=render(p,midi,8);
    require(hpBypass[1]>native[1]*.94f&&hpBypass[1]<native[1]*1.06f,"HP zero bypass even with resonance");
    setFilter(p,0,lsfx::synthFilterHpCutoff,45);setFilter(p,0,lsfx::synthFilterHpResonance,30);
    setFilter(p,0,lsfx::synthFilterType,2);setFilter(p,0,lsfx::synthFilterResonance,25);
    juce::MemoryBlock state;p.getStateInformation(state);
    Processor restored;restored.prepareToPlay(44100,256);restored.setStateInformation(state.getData(),int(state.getSize()));waitReady(restored);
    require(restored.synthFilterValue(0,lsfx::synthFilterType)==2&&std::abs(restored.synthFilterValue(0,lsfx::synthFilterCutoff)-.11f)<.0001f&&restored.synthFilterValue(0,lsfx::synthFilterResonance)==25&&restored.synthFilterValue(1,lsfx::synthFilterType)==0,"synth filter state persisted independently");
    require(restored.synthFilterValue(0,lsfx::synthFilterHpCutoff)==45&&restored.synthFilterValue(0,lsfx::synthFilterHpResonance)==30&&restored.synthFilterValue(1,lsfx::synthFilterHpCutoff)==0,"HP state persisted independently");
    restored.initializeInstance();waitReady(restored,false);require(restored.synthFilterValue(0,lsfx::synthFilterType)==0&&restored.synthFilterValue(0,lsfx::synthFilterHpCutoff)==0&&restored.synthFilterValue(0,lsfx::synthFilterHpResonance)==0,"initialize resets synth filters");
    std::cout<<"PASS: "<<(sfz?"SFZ":"SF2")<<" synth filter response, independence, native bypass and state\n";
}
// Verify actual native SF2 reverb return gain and the extended state range.
void testExtendedReverb(const juce::File& sf2) {
    auto setFx=[](Processor& p,int index,float value) {
        auto& param=p.fxParameter(index);
        param.setValueNotifyingHost(param.convertTo0to1(value));
    };
    auto readLevel=[](Processor& p) {
        auto& param=p.fxParameter(rvLevel);
        return juce::roundToInt(param.convertFrom0to1(param.getValue()));
    };
    auto tailEnergy=[&](int level) {
        Processor p;p.prepareToPlay(44100,256);p.loadFile(sf2);waitReady(p);
        require(readLevel(p)==70,"original reverb default");
        setChoice(p.midiFXParameter(),0);setChoice(p.effectsParameter(),1);
        setFx(p,rvType,4);setFx(p,rvTime,100);setFx(p,rvLevel,float(level));
        auto& gain=p.gainParameter();gain.setValueNotifyingHost(gain.convertTo0to1(-24.0f));
        require(readLevel(p)==level,"extended reverb host parameter");
        juce::AudioBuffer<float> audio(p.getTotalNumOutputChannels(),256);
        juce::MidiBuffer midi;
        midi.addEvent(juce::MidiMessage::controllerEvent(1,91,127),0);
        midi.addEvent(juce::MidiMessage::noteOn(1,60,juce::uint8(80)),0);
        for(int i=0;i<100;++i) {p.processBlock(audio,midi);midi.clear();}
        midi.addEvent(juce::MidiMessage::noteOff(1,60),0);
        double energy=0;
        for(int i=0;i<100;++i) {
            p.processBlock(audio,midi);midi.clear();
            for(int ch=0;ch<2;++ch) for(int n=0;n<256;++n) {
                const float v=audio.getSample(ch,n);
                require(std::isfinite(v),"nonfinite extended reverb");
                if(i>=30) energy+=double(v)*v;
            }
        }
        if(level==1000) {
            juce::MemoryBlock state;p.getStateInformation(state);
            Processor restored;restored.prepareToPlay(44100,256);
            restored.setStateInformation(state.getData(),int(state.getSize()));waitReady(restored);
            require(readLevel(restored)==1000,"extended reverb state round trip");
        }
        return energy;
    };
    const double normal=tailEnergy(100), extended=tailEnergy(1000);
    // The dry voice has ended. The only difference is the reverb return;
    // use a broad tolerance for residual release and engine block alignment.
    require(normal>1e-14&&extended>normal*25&&extended<normal*225,"SF2 extended wet return gain");
    // JUCE 8.0.12's wet coefficient is linear and independent of feedback.
    // Verify that the SFZ reverb backend really produces an extended wet tail.
    auto sfzTail=[](int level) {
        juce::Reverb reverb;reverb.setSampleRate(44100);
        juce::Reverb::Parameters params;params.roomSize=.76f;params.damping=.3f;
        params.width=.8f;params.wetLevel=float(level)*.0035f;params.dryLevel=.5f;
        reverb.setParameters(params);
        std::array<float,256> l{},r{};
        for(int i=0;i<10;++i) reverb.processStereo(l.data(),r.data(),256);
        l[0]=r[0]=.01f;reverb.processStereo(l.data(),r.data(),256);
        double energy=0;
        for(int i=0;i<100;++i) {
            l.fill(0);r.fill(0);reverb.processStereo(l.data(),r.data(),256);
            for(int n=0;n<256;++n) energy+=double(l[n])*l[n]+double(r[n])*r[n];
        }
        return energy;
    };
    const double sfzNormal=sfzTail(100),sfzExtended=sfzTail(1000);
    require(sfzNormal>0&&std::abs(sfzExtended/sfzNormal-100)<.1,"SFZ extended wet return gain");
    std::cout<<"PASS: extended reverb return, original default and saved state\n";
}
// Quick mixer controls are independent of gain and survive state round trips.
void testQuickMixer(const juce::File& sf2,const juce::File& sfz) {
    Processor p;p.prepareToPlay(44100,256);p.loadFile(sf2);waitReady(p);
    require(p.importSFZ(sfz,pack(0,3),1).wasOk(),"SFZ mapped for quick mixer");waitReady(p);
    setChoice(p.effectsParameter(),0);setChoice(p.midiFXParameter(),0);
    setChoice(p.routeParameter(1),1);
    juce::MidiBuffer midi;
    auto play=[&]{midi.addEvent(juce::MidiMessage::noteOn(1,60,juce::uint8(100)),0);midi.addEvent(juce::MidiMessage::noteOn(2,60,juce::uint8(100)),0);return render(p,midi,12);};
    auto peak=play();require(peak[0]>1e-5f&&peak[1]>1e-5f,"both channels audible");
    require(p.toggleMute(0),"mute enabled");peak=render(p,midi,12);
    require(peak[0]<1e-5f,"mute silences sounding SF2");
    p.allOff();render(p,midi,8);peak=play();require(peak[0]<1e-5f&&peak[1]>1e-5f,"muted SF2 rejects new notes");
    require(!p.toggleMute(0)&&p.toggleSolo(0),"unmute and solo");p.allOff();render(p,midi,8);
    peak=play();require(peak[0]>1e-5f&&peak[1]<1e-5f,"solo silences SFZ");
    require(p.toggleSolo(1),"multiple solo channels");p.allOff();render(p,midi,8);
    peak=play();require(peak[0]>1e-5f&&peak[1]>1e-5f,"both solo channels audible");
    require(p.toggleMute(1),"mute takes priority over solo");p.allOff();render(p,midi,8);
    peak=play();require(peak[0]>1e-5f&&peak[1]<1e-5f,"muted solo channel remains silent");
    require(p.channelGainParameter(0).get()==0.0f&&p.channelGainParameter(1).get()==0.0f,"gain unchanged by mute and solo");
    juce::MemoryBlock state;p.getStateInformation(state);Processor restored;restored.prepareToPlay(44100,256);restored.setStateInformation(state.getData(),int(state.getSize()));waitReady(restored);
    require(restored.isSolo(0)&&restored.isSolo(1)&&restored.isMuted(1),"mute and solo flags persisted");
    require(restored.silentMask()==0xfffeu,"restored solo silences all non-solo channels and muted channel 2");
    require(!restored.toggleSolo(0)&&!restored.toggleSolo(1),"clear restored solo flags");
    require(restored.silentMask()==2u,"without solo only restored mute remains");
    require(restored.toggleSolo(0)&&restored.toggleSolo(1),"restore solos before initialize");
    restored.initializeInstance();waitReady(restored,false);require(restored.silentMask()==0&&!restored.isSolo(0)&&!restored.isMuted(1),"initialize resets mute and solo");
    std::cout<<"PASS: quick mixer mute, solo, independent gains and state\n";
}
void testMidiReset(const juce::File& sf2,const juce::File& sfz) {
    Processor p; p.prepareToPlay(44100,256);p.loadFile(sf2);waitReady(p);
    require(p.importSFZ(sfz,pack(0,3),1).wasOk(),"SFZ mapped before MIDI reset");waitReady(p);
    setChoice(p.midiFXParameter(),0);setChoice(p.effectsParameter(),0);
    setChoice(p.routeParameter(0),sf2MultiOutput?1:0);
    p.channelGainParameter(0).setValueNotifyingHost(p.channelGainParameter(0).convertTo0to1(-3.0f));
    p.setInstrumentGain(pack(0,3),-4.0f);p.setNote(pack(0,0),60,{sf2MultiOutput?1:-1,-10,0,0});
    setComp(p,0,lsfx::compMix,20);
    juce::MidiBuffer midi;
    p.setControl(0,128,1000);
    midi.addEvent(juce::MidiMessage::controllerEvent(1,7,0),0);
    midi.addEvent(juce::MidiMessage::controllerEvent(1,11,0),0);
    midi.addEvent(juce::MidiMessage::controllerEvent(1,64,127),0);
    midi.addEvent(juce::MidiMessage::pitchWheel(1,16000),0);
    midi.addEvent(juce::MidiMessage::programChange(1,17),0);
    midi.addEvent(juce::MidiMessage::controllerEvent(2,1,127),0);
    render(p,midi,2);
    require(p.current(0)==pack(0,17)&&p.getControl(0,11)==0,"dirty SF2 state");
    require(p.getControl(1,1)==127,"dirty SFZ controller");
    require(p.resetMidi(),"reset accepted");
    render(p,midi,2);
    require(p.current(0)==pack(0,0)&&p.current(9)==pack(128,0),"default virtual addresses after reset");
    require(p.getControl(0,7)==100&&p.getControl(0,11)==127&&p.getControl(0,128)==0,"reset volume/expression/generator");
    require(findPreset(p.getView().presets,pack(0,3))!=nullptr,"reset retains mixed map");
    require(p.routeParameter(0).getIndex()==(sf2MultiOutput?1:0)&&std::abs(p.channelGainParameter(0).get()+3)<.01f&&p.compressorValue(0,lsfx::compMix)==20,"reset preserves mixer");
    require(p.instrumentGain(pack(0,3))==-4&&p.notesForProgram(pack(0,0)).at(60).level==-10,"reset preserves program gain and notes");
    require(p.effectsParameter().getIndex()==0,"manual effects preserved");
    midi.addEvent(juce::MidiMessage::noteOn(1,60,juce::uint8(100)),0);
    require(render(p,midi)[sf2MultiOutput?1:0]>1e-5f,"SF2 audible after reset");
    // New messages in the reset block must win over the initial defaults.
    require(p.resetMidi(),"second reset accepted");
    midi.addEvent(juce::MidiMessage::controllerEvent(1,7,81),0);
    midi.addEvent(juce::MidiMessage::programChange(1,3),0);
    render(p,midi,2);
    require(p.current(0)==pack(0,3)&&p.getControl(0,7)==81,"new song overrides reset");
    // Standalone SFZ starts with just channel 1 on program 0.
    Processor z;z.prepareToPlay(44100,256);z.loadFile(sfz);waitReady(z);
    const int initial=z.getControl(0,1);
    midi.addEvent(juce::MidiMessage::controllerEvent(1,1,127),0);
    midi.addEvent(juce::MidiMessage::pitchWheel(1,16383),0);render(z,midi,2);
    require(z.getControl(0,1)==127,"standalone SFZ dirty CC");
    require(z.resetMidi(),"standalone SFZ reset accepted");render(z,midi,2);
    require(z.current(0)==pack(0,0)&&z.current(1)==pack(0,1),"standalone SFZ default addresses");
    require(z.getControl(0,1)==initial,"standalone SFZ default CC");
    midi.addEvent(juce::MidiMessage::noteOn(1,60,juce::uint8(100)),0);
    require(render(z,midi)[0]>1e-5f,"standalone SFZ audible after reset");
    std::cout<<"PASS: MIDI reset restores defaults, retains map/mixer and accepts new song messages\n";
}
void testInstrumentEditor(const juce::File& sfz) {
    namespace ie=lsfx::instrument;
    auto dir=juce::File::getSpecialLocation(juce::File::tempDirectory).getNonexistentChildFile("LSFX-editor-smoke","",false);
    require(dir.createDirectory().wasOk(),"create editor test directory");
    struct Cleanup {juce::File dir;~Cleanup(){dir.deleteRecursively();}} cleanup{dir};
    auto original=sfz.withFileExtension("wav"),local=dir.getChildFile("Tone_C4.wav");
    require(original.copyFileTo(local),"copy WAV fixture");
    juce::AudioFormatManager formats;formats.registerBasicFormats();ie::Project p;p.name="Editor smoke";
    int id=p.addSample(ie::importSample(formats,local));require(p.addSample(ie::importSample(formats,local))==id,"duplicate import shared");
    p.addZones({id,id},ie::Mapping::velocity);require(local.deleteFile(),"delete only test copy of imported sample");
    auto archive=dir.getChildFile("test.lsfx-instrument");ie::saveProject(p,archive);
    require(archive.existsAsFile(),"project saved");auto q=ie::openProject(archive);
    require(q.samples.size()==1&&q.zones.size()==2&&q.samples[0].hash==p.samples[0].hash&&*q.samples[0].bytes==*p.samples[0].bytes,"portable archive round trip");
    require(q.zones[1].lowVel==64&&q.zones[0].highVel==63,"velocity layers preserved");
    q.zones[0].pan=-20;q.zones[0].ampRelease=80;q.zones[0].cutoff=3000;q.zones[0].choke=3;q.zones[0].chokeTarget=3;q.zones[0].mods={{202,8,1200,0,0,false},{202,48,-600,0,0,true}};ie::saveProject(q,archive,true);auto reopened=ie::openProject(archive);require(reopened.zones[0].pan==-20&&reopened.zones[0].ampRelease==80&&reopened.zones[0].cutoff==3000&&reopened.zones[0].choke==3&&reopened.zones[0].mods==q.zones[0].mods&&reopened.samples[0].frames>0,"expanded project round trip");
    auto sf2=ie::exportInstrument(q,dir.getChildFile("Editor.sf2"));
    q.format=ie::Format::sfz;auto newSfz=ie::exportInstrument(q,dir.getChildFile("Editor SFZ.sfz"));
    require(newSfz.existsAsFile()&&newSfz.getParentDirectory().getChildFile("Samples").getNumberOfChildFiles(juce::File::findFiles)==1,"portable SFZ sample sharing");
    bool refused=false;try{q.format=ie::Format::sf2;ie::exportInstrument(q,sf2);}catch(const std::exception&){refused=true;}require(refused,"existing SF2 must not be overwritten");
    for(auto file:{sf2,newSfz}){Processor sampler;sampler.prepareToPlay(44100,256);sampler.loadFile(file);waitReady(sampler);setChoice(sampler.effectsParameter(),0);juce::MidiBuffer midi;midi.addEvent(juce::MidiMessage::noteOn(1,60,juce::uint8(100)),0);require(render(sampler,midi)[0]>1e-5f,"generated instrument playback");}
    // Multi-program archive: retain two addresses, one shared original blob,
    // independent edits, and native SF2/SFZ exports with no main-map mutation.
    q.format=ie::Format::sf2;auto first=q;first.name="First";for(auto& z:first.zones)z.low=z.high=60;
    first.zones[0].level=-1236;first.zones[0].nativeGenerators={{37,17,first.zones[0].ampSustain}};auto second=first;second.name="Second";for(auto& z:second.zones)z.low=z.high=62;
    ie::Library library;ie::storeProgram(library,first,{2,4},false);ie::storeProgram(library,second,{128,0},false);
    auto multi=dir.getChildFile("library.lsfx-instrument");ie::saveProject(second,multi,false,library);auto bundle=ie::openLibraryProject(multi);
    require(bundle.programs.at({2,4}).zones[0].level==-1236&&bundle.programs.at({2,4}).zones[0].nativeGenerators==first.zones[0].nativeGenerators,"Exact gain/generator archive round trip failed");
    require(bundle.programs.size()==2&&bundle.programs.at({2,4}).name=="First"&&bundle.programs.at({128,0}).zones[0].low==62,"Library archive lost addresses or mapping");
    require(bundle.draft.samples[0].bytes==bundle.programs.at({2,4}).samples[0].bytes&&bundle.programs.at({2,4}).samples[0].bytes==bundle.programs.at({128,0}).samples[0].bytes,"Archive failed shared resource identity");
    {juce::ZipFile zip(multi);require(zip.getNumEntries()==2,"Archive duplicated original sample");}
    auto rawArchive=dir.getChildFile("Sequential library.lsfx-instrument");ie::saveProject(second,rawArchive,false,library,true);auto rawBundle=ie::openLibraryProject(rawArchive);
    auto equalAcrossArchives=[](ie::Project a,const ie::Project& b){if(a.samples.size()!=b.samples.size())return false;for(size_t i=0;i<a.samples.size();++i){if(*a.samples[i].bytes!=*b.samples[i].bytes)return false;a.samples[i].bytes=b.samples[i].bytes;}return ie::sameEditableProgram(a,b);};
    require(rawBundle.programs.size()==2&&equalAcrossArchives(rawBundle.draft,bundle.draft)&&equalAcrossArchives(rawBundle.programs.at({2,4}),bundle.programs.at({2,4})),"Sequential archive lost program data");
    require(rawBundle.draft.samples[0].bytes==rawBundle.programs.at({2,4}).samples[0].bytes,"Sequential archive lost shared audio identity");
    {auto out=rawArchive.createOutputStream();require(bool(out)&&out->setPosition(rawArchive.getSize()-1)&&out->truncate().wasOk(),"Cannot truncate test archive");}
    bool corruptRefused=false;try{ie::openLibraryProject(rawArchive);}catch(const std::exception&){corruptRefused=true;}require(corruptRefused,"Truncated sequential archive accepted");
    // New project is allowed regardless of dirty state. Detach from disk and
    // erase all editor history without changing the saved archive.
    juce::MemoryBlock archiveBytes;require(multi.loadFileAsData(archiveBytes),"Read saved library before reset");
    for(bool dirty:{false,true})for(auto format:{ie::Format::sf2,ie::Format::sfz}){
        ie::Draft draft;draft.project=bundle.draft;draft.project.format=format;draft.programs=bundle.programs;
        draft.savedFile=multi;draft.dirty=dirty;draft.undo.push_back(draft.project);draft.redo.push_back(draft.project);draft.clipboard=draft.project.zones.front();
        draft.position={5,3,4,7,2,36,3,14,2,1,1,128,4};
        ie::startNewProject(draft);
        require(draft.project.format==format&&draft.project.name=="New Instrument"&&draft.project.samples.empty()&&draft.project.zones.empty()&&draft.programs.empty(),"New project did not clear editor contents");
        require(draft.savedFile==juce::File{}&&!draft.dirty&&draft.undo.empty()&&draft.redo.empty()&&!draft.clipboard,"New project retained old save target or edit history");
        const auto& pos=draft.position;
        require(pos.page==0&&pos.sample==0&&pos.zone==0&&pos.parameter==0&&pos.mode==0&&pos.start==60&&pos.step==0&&pos.focus==10&&pos.modSource==129&&pos.modRow==0&&pos.modColumn==0&&pos.bank==0&&pos.program==0,"New project retained navigation state");
        juce::MemoryBlock after;require(multi.loadFileAsData(after)&&after==archiveBytes,"New project changed the saved archive");
    }
    auto multiSf2=ie::exportLibrary(bundle.draft,bundle.programs,dir.getChildFile("Library.sf2"));
    // Import entire sources into the independent editor library, save them,
    // then remove only disposable source copies before reopening/exporting.
    auto importedCopy=dir.getChildFile("Source copy.sf2");require(multiSf2.copyFileTo(importedCopy),"copy imported bank");
    auto whole=ie::importSourceLibrary(importedCopy);require(whole.programs.size()==2&&whole.programs.count({2,4})&&whole.programs.count({128,0}),"whole SF2 library import addresses");
    juce::MemoryBlock beforeImport,afterImport;require(multiSf2.loadFileAsData(beforeImport)&&importedCopy.loadFileAsData(afterImport)&&beforeImport==afterImport,"source SF2 modified by import");
    auto wholeArchive=dir.getChildFile("Imported bank.lsfx-instrument");ie::saveProject(whole.project,wholeArchive,false,whole.programs);require(importedCopy.deleteFile(),"delete disposable SF2 copy");whole={};
    auto wholeReload=ie::openLibraryProject(wholeArchive);require(wholeReload.programs.size()==2&&wholeReload.programs.at({2,4}).samples[0].bytes==wholeReload.programs.at({128,0}).samples[0].bytes,"imported archive not independent/shared");
    ie::exportLibrary(wholeReload.draft,wholeReload.programs,dir.getChildFile("Offline bank.sf2"));
    auto sfzCopy=newSfz.getParentDirectory().getSiblingFile("SFZ source copy");require(newSfz.getParentDirectory().copyDirectoryTo(sfzCopy),"copy SFZ and samples");
    auto wholeSfz=ie::importSourceLibrary(sfzCopy.getChildFile(newSfz.getFileName()));require(wholeSfz.programs.size()==1&&wholeSfz.programs.count({0,0}),"whole SFZ library import");
    auto sfzArchive=dir.getChildFile("Imported SFZ.lsfx-instrument");ie::saveProject(wholeSfz.project,sfzArchive,false,wholeSfz.programs);require(sfzCopy.deleteRecursively(),"delete disposable SFZ source copy");wholeSfz={};
    auto sfzReload=ie::openLibraryProject(sfzArchive);require(sfzReload.draft.format==ie::Format::sfz&&sfzReload.programs.at({0,0}).zones.size()==q.zones.size(),"SFZ archive lost mapping");ie::exportLibrary(sfzReload.draft,sfzReload.programs,dir.getChildFile("Offline SFZ.sfz"));
    auto mixed=wholeReload.programs;ie::storeProgram(mixed,sfzReload.draft,{3,7},false);
    auto mixedArchive=dir.getChildFile("Mixed.lsfx-instrument");ie::saveProject(sfzReload.draft,mixedArchive,false,mixed,false,ie::Address{3,7});
    auto mixedReload=ie::openLibraryProject(mixedArchive);require(mixedReload.programs.size()==3&&mixedReload.programs.at({2,4}).format==ie::Format::sf2&&mixedReload.programs.at({3,7}).format==ie::Format::sfz&&mixedReload.activeAddress==ie::Address{3,7},"Mixed project persistence failed");
    // A project is playable directly, without its original SF2/SFZ files.
    {Processor sampler;sampler.prepareToPlay(44100,256);sampler.loadFile(mixedArchive);waitReady(sampler);auto view=sampler.getView();require(view.presets.size()==3,"Direct mixed project catalog failed");require(findPreset(view.presets,pack(2,4))&&findPreset(view.presets,pack(3,7))&&findPreset(view.presets,pack(128,0)),"Direct project lost addresses");setChoice(sampler.effectsParameter(),0);setChoice(sampler.midiFXParameter(),0);
      for(auto addr:{ie::Address{2,4},ie::Address{3,7}}){sampler.allOff();juce::MidiBuffer midi;render(sampler,midi,2);sampler.select(0,addr.first,addr.second);midi.addEvent(juce::MidiMessage::noteOn(1,60,juce::uint8(100)),0);require(render(sampler,midi,8)[0]>1e-5f,"Direct project program silent");}
      juce::MemoryBlock state;sampler.getStateInformation(state);Processor restored;restored.prepareToPlay(44100,256);restored.setStateInformation(state.getData(),int(state.getSize()));waitReady(restored);require(restored.getView().presets.size()==3,"Direct project state restoration failed");}
    // TEST57: export the resolved map, not source banks or the full source project.
    {using lsfx::sf2export::Entry;auto srcSF2=dir.getChildFile("Map source.sf2"),srcProject=dir.getChildFile("Map project.lsfx-instrument");require(multiSf2.copyFileTo(srcSF2)&&mixedArchive.copyFileTo(srcProject),"Create map test sources");
      auto sfzDir=dir.getChildFile("Map SFZ source");require(newSfz.getParentDirectory().copyDirectoryTo(sfzDir),"Create map SFZ source");auto srcSFZ=sfzDir.getChildFile(newSfz.getFileName());
      std::vector<Entry> map{{ie::pathOf(srcSF2),2,4,0,9},{ie::pathOf(srcSFZ),0,0,7,20},{ie::pathOf(srcProject),3,7,128,127},{ie::pathOf(srcSF2),2,4,3,7}};
      auto transfer=ie::importMappedLibrary(map,ie::Address{7,20});require(transfer.programs.size()==4&&transfer.project.format==ie::Format::sfz&&transfer.programs.count({128,127})&&!transfer.programs.count({2,4}),"Resolved map import lost destination addresses or format");
      require(transfer.programs.at({0,9}).samples[0].bytes==transfer.programs.at({3,7}).samples[0].bytes,"Repeated source program duplicated audio");
      auto mapArchive=dir.getChildFile("Autonomous map.lsfx-instrument");ie::saveProject(transfer.project,mapArchive,false,transfer.programs,false,ie::Address{7,20});
      auto one=ie::importMappedLibrary({map.front()});auto out=ie::exportInstrument(one.project,dir.getChildFile("Mapped piano.sfz"));require(out.existsAsFile()&&out.getParentDirectory().getChildFile("Samples").isDirectory(),"Mapped single SFZ extraction failed");
      require(srcSF2.deleteFile()&&srcProject.deleteFile()&&sfzDir.deleteRecursively(),"Remove disposable map sources");auto reloaded=ie::openLibraryProject(mapArchive);require(reloaded.programs.size()==4&&reloaded.activeAddress==ie::Address{7,20}&&reloaded.programs.at({128,127}).format==ie::Format::sfz,"Autonomous mapped archive lost data");
      Processor mapped; mapped.prepareToPlay(44100,256);mapped.loadFile(mapArchive);waitReady(mapped);require(mapped.getView().presets.size()==4,"Autonomous mapped project playback catalog failed");
      std::atomic<bool> cancel{true};bool stopped=false;try{ie::saveProject(transfer.project,mapArchive,true,transfer.programs,false,{},&cancel);}catch(const std::exception&){stopped=true;}require(stopped&&ie::openLibraryProject(mapArchive).programs.size()==4,"Cancelled map save damaged destination");
      stopped=false;try{ie::exportInstrument(one.project,dir.getChildFile("Cancelled SFZ.sfz"),&cancel);}catch(const std::exception&){stopped=true;}require(stopped&&!dir.getChildFile("Cancelled SFZ").exists(),"Cancelled SFZ left files");}
    lsfx::sfzexport::Report mixedReport;auto mixedFont=ie::exportLibrary(mixedReload.draft,mixedReload.programs,dir.getChildFile("Mixed.sf2"),false,&mixedReport);{lsfx::sf2export::Source font(ie::pathOf(mixedFont));require(font.presets.size()==3&&font.presets.count({3,7}),"Mixed library conversion lost program");}
    auto singleFromSf2=ie::exportInstrument(mixedReload.programs.at({2,4}),dir.getChildFile("Single from SF2.sfz"));require(singleFromSf2.existsAsFile()&&singleFromSf2.getParentDirectory().getChildFile("Samples").isDirectory(),"Single SF2 to SFZ export failed");
    const auto originalExport=multiSf2.getSize();require(originalExport>0,"Initial library export missing");
    juce::MemoryBlock originalBytes;require(multiSf2.loadFileAsData(originalBytes),"Cannot read initial export");
    auto unchanged=[&]{juce::MemoryBlock bytes;return multiSf2.loadFileAsData(bytes)&&bytes==originalBytes;};
    bool refusedLibrary=false;try{ie::exportLibrary(bundle.draft,bundle.programs,multiSf2);}catch(const std::exception&){refusedLibrary=true;}
    require(refusedLibrary&&unchanged(),"Unconfirmed export changed an existing SF2");
    auto replacement=bundle.programs;replacement.at({2,4}).name="Replacement";
    auto invalid=replacement;invalid.at({2,4}).zones.clear();bool invalidRefused=false;
    try{ie::exportLibrary(bundle.draft,invalid,multiSf2,true);}catch(const std::exception&){invalidRefused=true;}
    require(invalidRefused&&unchanged(),"Failed confirmed export changed existing SF2");
    require(ie::exportLibrary(bundle.draft,replacement,multiSf2,true)==multiSf2&&!unchanged(),"Confirmed SF2 replacement failed");
    {lsfx::sf2export::Source verified(ie::pathOf(multiSf2));require(verified.presets.count({2,4})==1&&verified.presets.count({128,0})==1,"Replacement lost program addresses");}
    for(int bank:{2,128}){Processor sampler;sampler.prepareToPlay(44100,256);sampler.loadFile(multiSf2);waitReady(sampler);setChoice(sampler.effectsParameter(),0);int ch=bank==128?9:0;sampler.select(ch,bank,bank==128?0:4);juce::MidiBuffer midi;midi.addEvent(juce::MidiMessage::noteOn(ch+1,bank==128?62:60,juce::uint8(100)),0);require(render(sampler,midi,4)[0]>1e-5f,"Exported library bank/program not audible");}
    bundle.draft.format=ie::Format::sfz;for(auto& item:bundle.programs)item.second.format=ie::Format::sfz;
    auto multiSfz=ie::exportLibrary(bundle.draft,bundle.programs,dir.getChildFile("Library SFZ.sfz"));require(multiSfz.getChildFile("Samples").getNumberOfChildFiles(juce::File::findFiles)==1,"SFZ library duplicated audio");
    for(auto name:{"Bank002_Program004.sfz","Bank128_Program000.sfz"}){auto file=multiSfz.getChildFile(name);require(file.existsAsFile(),"SFZ library program missing");Processor sampler;sampler.prepareToPlay(44100,256);sampler.loadFile(file);waitReady(sampler);setChoice(sampler.effectsParameter(),0);juce::MidiBuffer midi;midi.addEvent(juce::MidiMessage::noteOn(1,file.getFileName().startsWith("Bank002")?60:62,juce::uint8(100)),0);require(render(sampler,midi,4)[0]>1e-5f,"SFZ library program not audible");}
    // Actual preview path, before any main SoundFont is loaded. Source WAV has
    // already been removed; only the project's immutable sample bytes remain.
    Processor preview;preview.prepareToPlay(44100,256);
    auto ready=[&]{for(int i=0;i<1500;++i){auto status=preview.instrumentPreview.getStatus();if(status.startsWith("Preview error"))throw std::runtime_error(status.toStdString());if(status=="Preview: ready, play MIDI"||status=="Preview: sample audition")return;std::this_thread::sleep_for(std::chrono::milliseconds(20));}throw std::runtime_error("Editor preview timed out");};
    const int initial=preview.current(0);
    for(auto fmt:{ie::Format::sf2,ie::Format::sfz}){
        q.format=fmt;for(auto& zone:q.zones){zone.low=zone.high=60;zone.pan=0;}
        preview.previewInstrument(q);ready();juce::MidiBuffer midi;
        midi.addEvent(juce::MidiMessage::noteOn(10,61,juce::uint8(100)),0);require(render(preview,midi,4)[0]<1e-6f,"Preview ignored mapping range");
        midi.addEvent(juce::MidiMessage::noteOn(10,60,juce::uint8(100)),0);auto peak=render(preview,midi,4);require(peak[0]>1e-5f&&peak[1]<1e-6f&&peak[2]<1e-6f,"Preview missing or leaked to auxiliary output");
        preview.instrumentPreview.panic();render(preview,midi,4);require(render(preview,midi,12)[0]<1e-5f,"Preview panic left audio");
        for(auto& zone:q.zones)zone.low=zone.high=62;
        preview.previewInstrument(q);if(fmt==ie::Format::sf2)require(preview.instrumentPreview.getStatus()=="Preview: ready, play MIDI","SF2 zone edit rebuilt preview");else ready();midi.addEvent(juce::MidiMessage::noteOn(1,60,juce::uint8(100)),0);require(render(preview,midi,4)[0]<1e-6f,"Preview retained stale mapping");
        midi.addEvent(juce::MidiMessage::noteOn(1,62,juce::uint8(100)),0);require(render(preview,midi,4)[0]>1e-5f,"Edited mapping not audible");
        preview.stopInstrumentPreview();preview.previewInstrument(q);require(preview.instrumentPreview.getStatus()=="Preview: ready, play MIDI","Reopening prepared editor rebuilt engine");
        midi.addEvent(juce::MidiMessage::noteOn(1,62,juce::uint8(100)),0);require(render(preview,midi,4)[0]>1e-5f,"Resident preview not immediately audible");
        for(int key:{64,65,66,67,68,69}){for(auto& zone:q.zones)zone.low=zone.high=key;preview.previewInstrument(q);ready();midi.addEvent(juce::MidiMessage::noteOn(1,key,juce::uint8(100)),0);require(render(preview,midi,4)[0]>1e-5f,"Repeated resident mapping failed");}

    }
    for(auto fmt:{ie::Format::sf2,ie::Format::sfz}){
        auto modded=q;modded.format=fmt;modded.zones.resize(1);auto& z=modded.zones[0];z.low=z.high=z.root=60;z.lowVel=1;z.highVel=127;z.pan=0;z.level=0;z.cutoff=19912;z.loopMode=1;z.loopStart=0;z.loopEnd=-1;z.mods={{202,48,fmt==ie::Format::sf2?960:-960,0,0,fmt==ie::Format::sfz}};
        preview.previewInstrument(modded);ready();juce::MidiBuffer midi;preview.instrumentPreview.panic();render(preview,midi,4);midi.addEvent(juce::MidiMessage::controllerEvent(1,74,0),0);midi.addEvent(juce::MidiMessage::noteOn(1,60,juce::uint8(100)),1);auto loud=render(preview,midi,8);require(loud[0]>1e-5f,"Modulation baseline silent");midi.addEvent(juce::MidiMessage::controllerEvent(1,74,127),0);render(preview,midi,24);auto quiet=render(preview,midi,8);require(quiet[0]<loud[0]*.1f,"Editor CC modulation did not attenuate held note");
    }
    preview.previewInstrument(q,0);ready();juce::MidiBuffer noMidi;require(render(preview,noMidi,4)[0]>1e-5f,"Raw sample audition missing");
    preview.stopInstrumentPreview();require(render(preview,noMidi,4)[0]<1e-6f&&!preview.getView().ready&&preview.current(0)==initial,"Preview changed empty main map");
    preview.loadFile(sf2);waitReady(preview);const auto before=preview.getView();const auto code=preview.current(0);
    preview.previewInstrument(q);ready();preview.stopInstrumentPreview();require(preview.getView().revision==before.revision&&preview.current(0)==code,"Preview altered loaded library or program");
    noMidi.addEvent(juce::MidiMessage::noteOn(1,60,juce::uint8(100)),0);require(render(preview,noMidi,4)[0]>1e-5f,"Main instrument not restored after editor");
    std::cout<<"PASS: editor MIDI preview SF2/SFZ, remap, dry main output, raw sample, main map isolation\n";
    std::cout<<"PASS: portable compressed project, deduplication, original removed, SF2 and SFZ audio playback, overwrite protection\n";
}
}
int main(int argc,char** argv) {
    if(argc!=4) return 2;
    try {
        juce::ScopedJuceInitialiser_GUI juceInit;
        const auto sf2=absolute(argv[1]), one=absolute(argv[2]), two=absolute(argv[3]);
        // Alt+O batches append in a single request; repeated paths exercise shared
        // source caching without requiring 130 separate audio fixtures.
        {Processor batch;batch.prepareToPlay(44100,256);juce::Array<juce::File> files;int omitted=-1;
         for(int i=0;i<130;++i)files.add(i%2?two:one);
         require(batch.appendOpenedSFZ(files,omitted).wasOk()&&omitted==0,"batch open accepted");waitReady(batch);
         auto v=batch.getView();require(v.presets.size()==130&&findPreset(v.presets,pack(1,0))->path==one.getFullPathName(),"batch bank rollover");
         require(batch.clearLocation(0,3).wasOk(),"clear batch hole");waitReady(batch);files.clear();files.add(one);files.add(two);
         require(batch.appendOpenedSFZ(files,omitted).wasOk()&&omitted==0,"append to populated map");waitReady(batch);v=batch.getView();
         require(v.presets.size()==131&&findPreset(v.presets,pack(0,3))->path==one.getFullPathName()&&findPreset(v.presets,pack(1,2))->path==two.getFullPathName(),"first free addresses");
         juce::MemoryBlock state;batch.getStateInformation(state);Processor reloaded;reloaded.prepareToPlay(44100,256);reloaded.setStateInformation(state.getData(),int(state.getSize()));waitReady(reloaded);
         require(reloaded.getView().presets.size()==131,"batch map state restored");
         batch.loadFile(sf2);waitReady(batch);require(findPreset(batch.getView().presets,pack(1,2))==nullptr,"SF2 replaces batch");
         std::cout<<"PASS: SFZ batch, bank rollover, fill holes, state and SF2 replacement\n";
        }
        Processor p; p.prepareToPlay(44100,256);
        p.loadFile(sf2); waitReady(p);
        require(p.importSFZ(one,pack(0,3),1).wasOk(),"SFZ import one"); waitReady(p);
        require(p.importSFZ(two,pack(0,4),2).wasOk(),"SFZ import two"); waitReady(p);
        const auto v=p.getView();
        require(findPreset(v.presets,pack(0,0))!=nullptr,"original SF2 retained");
        require(findPreset(v.presets,pack(0,3))&&findPreset(v.presets,pack(0,3))->path==one.getFullPathName(),"first SFZ mapped");
        require(findPreset(v.presets,pack(0,4))&&findPreset(v.presets,pack(0,4))->path==two.getFullPathName(),"second SFZ mapped");
        setChoice(p.effectsParameter(),0); setChoice(p.midiFXParameter(),0);
        setChoice(p.routeParameter(1),1); setChoice(p.routeParameter(2),2);
        juce::MidiBuffer midi;
        midi.addEvent(juce::MidiMessage::noteOn(1,60,juce::uint8(100)),0);
        midi.addEvent(juce::MidiMessage::noteOn(2,60,juce::uint8(100)),17);
        midi.addEvent(juce::MidiMessage::noteOn(3,60,juce::uint8(100)),103);
        auto peak=render(p,midi);
        std::cout<<"Hybrid peaks: "<<peak[0]<<", "<<peak[1]<<", "<<peak[2]<<std::endl;
        require(peak[0]>1e-5f&&peak[1]>1e-5f&&peak[2]>1e-5f,"three independent outputs");
        // Clear all notes, then ensure an SFZ alone is never duplicated into Main.
        p.allOff(); render(p,midi,12);
        midi.addEvent(juce::MidiMessage::noteOn(2,60,juce::uint8(100)),11);
        peak=render(p,midi);
        require(peak[1]>1e-5f&&peak[0]<1e-5f&&peak[2]<1e-5f,"SFZ only on its separate output");
        const float unityPeak=peak[1];
        p.allOff(); render(p,midi,12);
        p.setInstrumentGain(pack(0,3),-12.0f); render(p,midi,8); // allow the gain ramp to settle
        require(p.instrumentGain(pack(0,3))==-12.0f&&p.instrumentGain(pack(0,4))==0.0f,"independent address gains");
        require(p.channelGainParameter(1).get()==0.0f,"instrument gain does not alter channel gain");
        midi.addEvent(juce::MidiMessage::noteOn(2,60,juce::uint8(100)),11);
        peak=render(p,midi);
        require(peak[1]>unityPeak*0.20f&&peak[1]<unityPeak*0.32f,"SFZ instrument gain applied to audio");
        p.allOff(); render(p,midi,12);
        // Select a second instance of the same SFZ. The worker must prepare the
        // extra slot without loading on the audio thread or touching the first.
        p.select(1,0,4);
        // One note-on, arriving while the new SFZ slot is not yet ready. No
        // retries of the note-on: the worker activation must recover the key.
        midi.addEvent(juce::MidiMessage::noteOn(2,60,juce::uint8(100)),0);
        midi.addEvent(juce::MidiMessage::noteOn(3,60,juce::uint8(100)),0);
        peak=render(p,midi,1);
        bool duplicateReady=peak[1]>1e-5f;
        for(int tries=0;tries<100&&!duplicateReady;++tries) {
            std::this_thread::sleep_for(std::chrono::milliseconds(20));
            peak=render(p,midi,2); duplicateReady=peak[1]>1e-5f;
        }
        require(duplicateReady,"held note recovered on second channel using same SFZ");
        midi.addEvent(juce::MidiMessage::noteOff(2,60),0);
        peak=render(p,midi,8);
        require(peak[2]>1e-5f,"note-off on one SFZ channel must not stop another channel");
        std::cout<<"PASS: SFZ deferred held note and independent channel release\n";
        p.allOff(); render(p,midi,12);
        midi.addEvent(juce::MidiMessage::noteOn(2,60,juce::uint8(100)),0);
        midi.addEvent(juce::MidiMessage::noteOn(3,60,juce::uint8(100)),0);
        peak=render(p,midi);
        require(peak[1]>1e-5f&&peak[2]>1e-5f&&peak[0]<1e-5f,"same source independent channels");
        p.setInstrumentGain(pack(0,4),-3.5f);
        juce::MemoryBlock state; p.getStateInformation(state);
        Processor restored; restored.prepareToPlay(44100,256); restored.setStateInformation(state.getData(),int(state.getSize())); waitReady(restored);
        const auto restoredView=restored.getView();
        require(findPreset(restoredView.presets,pack(0,3))&&findPreset(restoredView.presets,pack(0,4)),"SFZ map persisted");
        require(restored.current(1)==pack(0,4)&&restored.current(2)==pack(0,4),"channel addresses persisted");
        require(restored.instrumentGain(pack(0,3))==-12.0f&&restored.instrumentGain(pack(0,4))==-3.5f,"per-program SFZ gains persisted");
        require(restored.channelGainParameter(1).get()==0.0f,"channel gain persisted independently");
        midi.addEvent(juce::MidiMessage::noteOn(2,60,juce::uint8(100)),0);
        midi.addEvent(juce::MidiMessage::noteOn(3,60,juce::uint8(100)),0);
        peak=render(restored,midi);
        require(peak[1]>1e-5f&&peak[2]>1e-5f&&peak[0]<1e-5f,"restored hybrid playback");
        require(restored.importSFZ(one,pack(0,4),2).wasOk(),"replace mapped SFZ"); waitReady(restored);
        require(restored.instrumentGain(pack(0,4))==0.0f&&restored.instrumentGain(pack(0,3))==-12.0f,"only replaced address gain reset");
        restored.initializeInstance(); waitReady(restored,false); require(restored.getView().presets.empty(),"initialize clears map");
        require(restored.instrumentGain(pack(0,3))==0.0f,"initialize clears SFZ gains");
        std::cout<<"PASS: SF2 + two SFZs, separate routing, duplicate source, state restore, initialize\n";
        // Exercise the real JUCE audio decoder as used by Alt+E, with the WAV generated by CI.
        juce::AudioFormatManager exportFormats; exportFormats.registerBasicFormats();
        juce::TemporaryFile convertedExport(juce::String(".sf2"));
        lsfx::sfzexport::Report conversionReport;
        lsfx::sfzexport::convert(std::filesystem::u8path(one.getFullPathName().toRawUTF8()),
            std::filesystem::u8path(convertedExport.getFile().getFullPathName().toRawUTF8()),
            [&](const lsfx::sf2export::Path& path){return decodeSfzExportSample(exportFormats,path,nullptr);},conversionReport);
        require(conversionReport.regions==1,"real WAV decoder and SFZ conversion");
        Processor exported; exported.prepareToPlay(44100,256);exported.loadFile(convertedExport.getFile());waitReady(exported);
        setChoice(exported.effectsParameter(),0);midi.clear();midi.addEvent(juce::MidiMessage::noteOn(1,60,juce::uint8(100)),0);
        require(render(exported,midi)[0]>1e-5f,"converted real WAV playback");
        std::cout<<"PASS: actual JUCE WAV decode, SFZ export and processor reload\n";
        // A deletion must mask the underlying base bank, survive state restore,
        // and not remove unrelated SFZs or the GM percussion bank.
        Processor deleted;deleted.prepareToPlay(44100,256);deleted.loadFile(sf2);waitReady(deleted);
        require(deleted.importSFZ(one,pack(0,3),0).wasOk(),"add SFZ before delete");waitReady(deleted);
        require(deleted.importSFZ(two,pack(1,4),1).wasOk(),"add SFZ in other bank");waitReady(deleted);
        deleted.setNote(pack(0,3),36,{2,-30,10,5});deleted.setNote(pack(1,4),38,{lsfx::maxOutputRoute,20,0,0});
        deleted.setNoteLearnChannel(0);auto eventBefore=deleted.lastLearnedNote();
        midi.clear();midi.addEvent(juce::MidiMessage::noteOn(2,42,juce::uint8(100)),0);render(deleted,midi,1);
        require(deleted.lastLearnedNote()==eventBefore,"other MIDI channel ignored by learn");
        midi.addEvent(juce::MidiMessage::noteOn(1,36,juce::uint8(100)),0);render(deleted,midi,1);
        auto event=deleted.lastLearnedNote();require(event!=eventBefore&&(event&127u)==36&&int((event&0xffffffffull)>>7)==pack(0,3),"capture note with mapped program");
        deleted.setNoteLearnChannel(-1);
        require(deleted.clearLocation(0,0).wasOk(),"delete base program");waitReady(deleted);
        require(!findPreset(deleted.getView().presets,pack(0,0)),"base program masked");
        require(findPreset(deleted.getView().presets,pack(0,3))!=nullptr,"unrelated program retained");
        setChoice(deleted.effectsParameter(),0);setChoice(deleted.midiFXParameter(),0);
        deleted.allOff();midi.clear();render(deleted,midi,2);
        deleted.select(2,0,0);midi.addEvent(juce::MidiMessage::noteOn(3,60,juce::uint8(100)),0);
        const auto silent=render(deleted,midi,8);require(silent[0]<1e-5f&&silent[1]<1e-5f&&silent[2]<1e-5f,"deleted program must be silent");
        juce::MemoryBlock deletedState;deleted.getStateInformation(deletedState);
        Processor deletedRestore;deletedRestore.prepareToPlay(44100,256);deletedRestore.setStateInformation(deletedState.getData(),int(deletedState.getSize()));waitReady(deletedRestore);
        require(!findPreset(deletedRestore.getView().presets,pack(0,0)),"delete persisted");
        require(deletedRestore.notesForProgram(pack(0,3)).at(36).output==2,"draft note assignment persisted");
        require(deletedRestore.clearLocation(0,-1).wasOk(),"delete bank");waitReady(deletedRestore);
        const auto cleared=deletedRestore.getView();
        require(!findPreset(cleared.presets,pack(0,3))&&findPreset(cleared.presets,pack(1,4))&&findPreset(cleared.presets,pack(128,0)),"bank deletion preserves other banks");
        require(deletedRestore.notesForProgram(pack(0,3)).empty()&&deletedRestore.notesForProgram(pack(1,4)).at(38).output==lsfx::maxOutputRoute,"bank delete clears only its note settings");
        require(deletedRestore.importSF2(sf2,0,0,0,0,0).wasOk(),"refill deleted program");waitReady(deletedRestore);
        require(findPreset(deletedRestore.getView().presets,pack(0,0))!=nullptr,"new import refills tombstone");
        require(deletedRestore.clearLocation(0,-1).wasOk(),"clear bank again");waitReady(deletedRestore);
        require(deletedRestore.clearLocation(1,-1).wasOk(),"clear second bank");waitReady(deletedRestore);
        require(deletedRestore.clearLocation(128,-1).wasOk(),"clear final bank");waitReady(deletedRestore,false);
        require(deletedRestore.getView().presets.empty()&&deletedRestore.notesForProgram(pack(1,4)).empty(),"last deletion releases map and note state");
        std::cout<<"PASS: persistent virtual map deletion, refilling, draft note state and MIDI learn\n";
        testInstrumentEditor(one);
        testMidiReset(sf2,one);
        testQuickMixer(sf2,one);
        testExtendedReverb(sf2);
        testChannelCompression(one,true);testChannelEQ(one,true);testSynthFilter(one,true);testSfzVoiceFilterEnvelope(one);testLastSfzOutput(one);
        if constexpr(sf2MultiOutput) {testChannelCompression(sf2,false);testChannelEQ(sf2,false);testSynthFilter(sf2,false);testAllSf2Outputs(sf2);testNoteRouting(sf2);}
    } catch(const std::exception& e) {std::cerr<<"FAIL: "<<e.what()<<'\n';return 1;}
}
