#include "../Source/ShortcutPreferences.h"
#include <iostream>
int main(){
    juce::ScopedJuceInitialiser_GUI gui;
    using namespace lsfx::shortcuts;
    Settings s; int failures=0;
    auto check=[&](bool ok){if(!ok)++failures;};
    auto grid=indexOf("grid"), theme=indexOf("theme"), page3=indexOf("page3"), rename=indexOf("renamePreset");
    check(definitions.size()==80);
    for(size_t i=0;i<definitions.size();++i)for(size_t j=i+1;j<definitions.size();++j)
        check(!(definitions[i].scope&definitions[j].scope)||definitions[i].original!=definitions[j].original);
    K output;
    {
        Settings local;
        const Chord up{K::upKey,ctrl}, down{K::downKey,ctrl};
        const Chord programUp{K::upKey,ctrl|alt}, programDown{K::downKey,ctrl|alt};
        const Chord bankUp{K::upKey,alt|shift}, bankDown{K::downKey,alt|shift};
        for(int scope:{mainScope,gridScope}) {
            check(local.assigned(up,scope)==indexOf("mainPrevChannel"));
            check(local.assigned(down,scope)==indexOf("mainNextChannel"));
            check(local.assigned({'M',shift},scope)==indexOf("channelMute"));
            check(local.assigned({'S',shift},scope)==indexOf("channelSolo"));
            check(local.assigned({'M',0},scope)<0&&local.assigned({'S',0},scope)<0);
            check(local.assigned({'+',0},scope)==indexOf("masterGainUp"));
            check(local.assigned({'-',0},scope)==indexOf("masterGainDown"));
            check(local.assigned({K::leftKey,ctrl},scope)==indexOf("channelPanLeft"));
            check(local.assigned({K::upKey,ctrl|shift},scope)==indexOf("channelGainUp"));
            check(local.assigned(programUp,scope)==indexOf("gridPrevProgram"));
            check(local.assigned(programDown,scope)==indexOf("gridNextProgram"));
            check(local.assigned(bankUp,scope)==indexOf("gridPrevBank"));
            check(local.assigned(bankDown,scope)==indexOf("gridNextBank"));
            for(const auto chord:{programUp,programDown,bankUp,bankDown})
                check(local.translate(toKey(chord),scope,output)&&fromKey(output)==chord);
        }
        check(local.assigned(up,2)==indexOf("previousZone"));
        check(local.assigned(programUp,2)==indexOf("previousBank"));
        check(local.assigned(programDown,2)==indexOf("nextBank"));
        check(local.assigned(bankUp,2)<0&&local.assigned(bankDown,2)<0);
        for(int scope:{4,8,16,32})
            for(const auto chord:{programUp,programDown,bankUp,bankDown})
                check(local.assigned(chord,scope)<0);
        check(local.change(indexOf("mainPrevChannel"),{'J',alt}).isEmpty());
        check(!local.translate(toKey(up),mainScope,output));
        check(!local.translate(toKey(up),gridScope,output));
        check(local.translate(toKey({'J',alt}),mainScope,output)&&fromKey(output)==up);
        check(local.translate(toKey({'J',alt}),gridScope,output)&&fromKey(output)==up);
        check(local.change(indexOf("gridPrevProgram"),{'J',alt}).isNotEmpty());
        check(local.change(indexOf("gridPrevProgram"),{'H',alt}).isEmpty());
        for(int scope:{mainScope,gridScope}) {
            check(local.translate(toKey({'H',alt}),scope,output)&&fromKey(output)==programUp);
            check(!local.translate(toKey(programUp),scope,output));
        }
        check(local.change(indexOf("gridNextBank"),disabledChord).isEmpty());
        for(int scope:{mainScope,gridScope}) check(!local.translate(toKey(bankDown),scope,output));
        check(local.change(indexOf("channelMute"),{'X',0}).isEmpty());
        check(local.translate(toKey({'X',0}),mainScope,output)&&fromKey(output)==Chord{'M',shift});
        check(local.translate(toKey({'X',0}),gridScope,output)&&fromKey(output)==Chord{'M',shift});
        check(local.change(indexOf("channelSolo"),{'Q',shift}).isEmpty());
        check(local.change(indexOf("channelMute"),{'S',shift}).isEmpty());
        for(int scope:{mainScope,gridScope}) {
            check(local.translate(toKey({'S',shift}),scope,output)&&fromKey(output)==Chord{'M',shift});
            check(local.translate(toKey({'Q',shift}),scope,output)&&fromKey(output)==Chord{'S',shift});
        }
        check(local.change(indexOf("channelMute"),{K::leftKey,alt|shift}).isEmpty());
        check(local.change(indexOf("channelMute"),{K::F4Key,alt}).isNotEmpty());
        check(local.change(indexOf("channelMute"),{K::tabKey,shift}).isNotEmpty());
        check(local.change(indexOf("channelMute"),{'C',ctrl}).isNotEmpty());
        check(fromKey(K(K::numberPadAdd,juce::ModifierKeys(),'+'))==Chord{'+',0});
        check(fromKey(K('=',juce::ModifierKeys(shift),'+'))==Chord{'+',0});
    }

    check(s.translate(toKey({'L',alt}),1,output)&&fromKey(output)==Chord{'L',alt});
    check(s.change(grid,{'J',alt}).isEmpty());
    check(!s.translate(toKey({'L',alt}),1,output));
    check(s.translate(toKey({'J',alt}),1,output)&&fromKey(output)==Chord{'L',alt});
    check(s.change(theme,{'K',alt}).isNotEmpty());
    check(s.change(page3,{K::F4Key,0}).isNotEmpty());
    check(s.change(page3,{'L',alt}).isEmpty());
    check(s.translate(toKey({'L',alt}),2,output)&&fromKey(output)==Chord{K::F3Key,0});
    check(!s.translate(toKey({K::F3Key,0}),2,output));
    check(s.change(rename,{'J',alt}).isEmpty());
    check(s.searchNext({'J',alt},grid)==rename);
    check(s.change(theme,disabledChord).isEmpty());
    check(s.hint("theme").isEmpty());
    check(!s.translate(toKey({'K',ctrl|alt}),1,output)&&!s.translate(toKey({'K',ctrl|alt}),2,output));
    for (const auto* id : {"deleteMapLocation", "deleteNote", "deletePreset", "deleteInstrumentItem", "insertInstrumentItem", "auditionOrLoad"}) {
        const auto row=indexOf(id); check(row>=0); if(row<0)continue;
        const auto scope=definitions[size_t(row)].scope;
        const auto original=definitions[size_t(row)].original;
        Settings local;
        check(local.translate(toKey(original),scope,output)&&fromKey(output)==original);
        check(local.change(row,{'J',alt}).isEmpty());
        check(!local.translate(toKey(original),scope,output));
        check(local.translate(toKey({'J',alt}),scope,output)&&fromKey(output)==original);
        check(local.change(row,disabledChord).isEmpty());
        check(!local.translate(toKey(original),scope,output));
    }
    auto file=juce::File::getSpecialLocation(juce::File::tempDirectory).getNonexistentChildFile("lsfx-shortcuts-test",".xml");
    check(s.save(file));auto loaded=Settings::load(file);for(size_t i=0;i<definitions.size();++i)check(s.get(int(i))==loaded.get(int(i)));file.deleteFile();
    // Migrate TEST7.1 XML (all old defaults were saved explicitly).
    {
        juce::XmlElement old("SHORTCUTS");
        auto add=[&](const char* id,Chord c){auto* key=old.createNewChildElement("KEY");key->setAttribute("id",id);key->setAttribute("code",c.code);key->setAttribute("mods",c.mods);};
        add("mainPrevChannel",{K::upKey,ctrl});add("mainNextChannel",{K::downKey,ctrl});
        add("gridPrevProgram",{K::upKey,ctrl});add("gridNextProgram",{K::downKey,ctrl});
        add("channelMute",{'X',0});add("channelSolo",disabledChord);
        check(file.replaceWithText(old.toString()));
        auto migrated=Settings::load(file);
        check(migrated.get("mainPrevChannel")==Chord{K::upKey,ctrl});
        check(migrated.get("gridPrevProgram")==Chord{K::upKey,ctrl|alt});
        check(migrated.get("gridNextProgram")==Chord{K::downKey,ctrl|alt});
        check(migrated.get("gridPrevBank")==Chord{K::upKey,alt|shift});
        check(migrated.get("channelMute")==Chord{'X',0});
        check(migrated.get("channelSolo")==disabledChord);
        check(migrated.save(file));
        auto roundtrip=Settings::load(file);
        for(size_t i=0;i<definitions.size();++i)check(roundtrip.get(int(i))==migrated.get(int(i)));
        // Previously independent custom chords can conflict after sharing scopes.
        juce::XmlElement conflict("SHORTCUTS");
        for(auto id:{"mainPrevChannel","gridPrevProgram"}) {auto* key=conflict.createNewChildElement("KEY");key->setAttribute("id",id);key->setAttribute("code",'J');key->setAttribute("mods",alt);}
        check(file.replaceWithText(conflict.toString()));
        migrated=Settings::load(file);
        check(migrated.get("mainPrevChannel")==Chord{'J',alt});
        check(migrated.get("gridPrevProgram")==disabledChord);
        file.deleteFile();
    }
    // TEST11 saved defaults migrate to Shift without resetting custom assignments.
    {
        juce::XmlElement old("SHORTCUTS");old.setAttribute("version",2);
        auto add=[&](const char* id,Chord c){auto* key=old.createNewChildElement("KEY");key->setAttribute("id",id);key->setAttribute("code",c.code);key->setAttribute("mods",c.mods);};
        add("channelMute",{'M',0});add("channelSolo",{'S',0});add("gridPrevProgram",{'H',alt});
        check(file.replaceWithText(old.toString()));
        auto migrated=Settings::load(file);
        check(migrated.get("channelMute")==Chord{'M',shift});
        check(migrated.get("channelSolo")==Chord{'S',shift});
        check(migrated.get("gridPrevProgram")==Chord{'H',alt});
        check(migrated.save(file));auto restored=Settings::load(file);
        check(restored.get("channelMute")==Chord{'M',shift});
        check(restored.get("channelSolo")==Chord{'S',shift});file.deleteFile();
    }
    // Current version-3 preferences retain stable IDs, custom keys and disabled commands.
    {
        Settings prior;
        check(prior.change(indexOf("gridPrevProgram"),{'H',alt}).isEmpty());
        check(prior.change(indexOf("gridNextBank"),disabledChord).isEmpty());
        check(prior.save(file));
        auto restored=Settings::load(file);
        for(int scope:{mainScope,gridScope}) {
            check(restored.translate(toKey({'H',alt}),scope,output)&&fromKey(output)==Chord{K::upKey,ctrl|alt});
            check(!restored.translate(toKey({K::upKey,ctrl|alt}),scope,output));
            check(!restored.translate(toKey({K::downKey,alt|shift}),scope,output));
        }
        file.deleteFile();
    }
    loaded.reset();check(loaded.get("theme")==Chord{'K',ctrl|alt});
    std::cout<<"Shortcut settings failures: "<<failures<<"\n";return failures!=0;
}
