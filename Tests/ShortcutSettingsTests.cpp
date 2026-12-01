#include "../Source/ShortcutPreferences.h"
#include <iostream>
int main(){
    juce::ScopedJuceInitialiser_GUI gui;
    using namespace lsfx::shortcuts;
    Settings s; int failures=0;
    auto check=[&](bool ok){if(!ok)++failures;};
    auto grid=indexOf("grid"), theme=indexOf("theme"), page3=indexOf("page3"), rename=indexOf("renamePreset");
    check(definitions.size()==78);
    for(size_t i=0;i<definitions.size();++i)for(size_t j=i+1;j<definitions.size();++j)
        check(!(definitions[i].scope&definitions[j].scope)||definitions[i].original!=definitions[j].original);
    K output;
    {
        Settings local;
        const Chord up{K::upKey,ctrl}, down{K::downKey,ctrl};
        check(local.assigned(up,mainScope)==indexOf("mainPrevChannel"));
        check(local.assigned(up,gridScope)==indexOf("gridPrevProgram"));
        check(local.assigned(up,2)==indexOf("previousZone"));
        check(local.assigned(down,mainScope)==indexOf("mainNextChannel"));
        check(local.assigned(down,gridScope)==indexOf("gridNextProgram"));
        check(local.assigned({'M',0},gridScope)<0);
        check(local.assigned({'S',0},gridScope)<0);
        check(local.assigned({'+',0},gridScope)<0);
        check(local.assigned({K::leftKey,ctrl},mainScope)==indexOf("channelPanLeft"));
        check(local.assigned({K::leftKey,ctrl},gridScope)==indexOf("channelPanLeft"));
        check(local.change(indexOf("mainPrevChannel"),{'J',alt}).isEmpty());
        check(!local.translate(toKey(up),mainScope,output));
        check(local.translate(toKey(up),gridScope,output)&&fromKey(output)==up);
        check(local.translate(toKey({'J',alt}),mainScope,output)&&fromKey(output)==up);
        check(local.change(indexOf("gridPrevProgram"),{'J',alt}).isEmpty());
        check(local.change(indexOf("channelMute"),{'X',0}).isEmpty());
        check(local.translate(toKey({'X',0}),mainScope,output)&&fromKey(output)==Chord{'M',0});
        check(local.translate(toKey({'X',0}),gridScope,output)&&fromKey(output)==Chord{'X',0});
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
    loaded.reset();check(loaded.get("theme")==Chord{'K',ctrl|alt});
    std::cout<<"Shortcut settings failures: "<<failures<<"\n";return failures!=0;
}
