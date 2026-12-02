// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <array>

namespace lsfx::shortcuts
{
// Stable command IDs, not display names or row numbers, are persisted.
struct Chord
{
    int code = 0, mods = 0;
    bool operator== (const Chord& other) const { return code == other.code && mods == other.mods; }
    bool operator!= (const Chord& other) const { return !(*this == other); }
};
inline constexpr Chord disabledChord {};
constexpr int alt = juce::ModifierKeys::altModifier;
constexpr int ctrl = juce::ModifierKeys::ctrlModifier;
constexpr int shift = juce::ModifierKeys::shiftModifier;
constexpr int command = juce::ModifierKeys::commandModifier;
constexpr int modifierMask = alt | ctrl | shift | command;
using K = juce::KeyPress;
inline constexpr int mainScope=1, gridScope=64;
struct Definition { const char* id; const char* name; Chord original; int scope; };
inline const std::array definitions {
    Definition {"theme", "Toggle Standard / Keyboard theme", {'K', ctrl | alt}, 67},
    Definition {"open", "Open file", {'O', alt}, 65},
    Definition {"grid", "Open general parameters", {'L', alt}, 65},
    Definition {"channel", "MIDI channel / Notes: MIDI learn", {'M', alt}, 69},
    Definition {"bank", "Bank", {'K', alt}, 65},
    Definition {"program", "Program", {'P', alt}, 65},
    Definition {"master", "Master output gain", {'G', alt}, 65},
    Definition {"gains", "Channel gains", {'U', alt}, 65},
    Definition {"routing", "Output routing", {'R', alt}, 65},
    Definition {"initialize", "Initialize", {'I', alt}, 65},
    Definition {"about", "About", {'A', alt}, 65},
    Definition {"export", "Export", {'E', alt}, 65},
    Definition {"instrument", "Instrument Editor", {'T', alt}, 65},
    Definition {"status", "Status", {'S', alt}, 65},
    Definition {"browser", "Preset browser / close browser", {'B', alt}, 73},
    Definition {"value", "Parameter value", {'V', alt}, 65},
    Definition {"close", "Close parameters / browser / About", {'C', alt}, 89},
    Definition {"notes", "Open / close note assignments", {K::returnKey, alt}, 69},
    Definition {"panic", "All sounds off", {K::returnKey, ctrl}, 71},
    Definition {"midiReset", "MIDI reset", {'M', ctrl | alt}, 69},
    Definition {"save", "Save preset / instrument project", {'S', ctrl}, 67},
    Definition {"saveAs", "Save as", {'S', ctrl | shift}, 67},
    Definition {"up", "Increase value / previous Keyboard block", {K::upKey, alt}, 71},
    Definition {"down", "Decrease value / next Keyboard block", {K::downKey, alt}, 71},
    Definition {"stepDown", "Decrease Step", {K::leftKey, alt}, 71},
    Definition {"stepUp", "Increase Step", {K::rightKey, alt}, 71},
    Definition {"largeUp", "Increase value (large)", {K::pageUpKey, alt}, 71},
    Definition {"largeDown", "Decrease value (large)", {K::pageDownKey, alt}, 71},
    Definition {"maximum", "Maximum value", {K::homeKey, alt}, 71},
    Definition {"minimum", "Minimum value", {K::endKey, alt}, 71},
    Definition {"first", "First grid position", {K::homeKey, ctrl}, 71},
    Definition {"last", "Last grid position", {K::endKey, ctrl}, 71},
    Definition {"mainPrevChannel", "Main / Parameters: Previous MIDI channel", {K::upKey, ctrl}, mainScope | gridScope},
    Definition {"mainNextChannel", "Main / Parameters: Next MIDI channel", {K::downKey, ctrl}, mainScope | gridScope},
    Definition {"gridPrevProgram", "Main / Parameters: Previous program", {K::upKey, ctrl | alt}, mainScope | gridScope},
    Definition {"gridNextProgram", "Main / Parameters: Next program", {K::downKey, ctrl | alt}, mainScope | gridScope},
    Definition {"gridPrevBank", "Main / Parameters: Previous bank", {K::upKey, alt | shift}, mainScope | gridScope},
    Definition {"gridNextBank", "Main / Parameters: Next bank", {K::downKey, alt | shift}, mainScope | gridScope},
    Definition {"channelGainUp", "Main / Parameters: Increase channel output gain", {K::upKey, ctrl | shift}, mainScope | gridScope},
    Definition {"channelGainDown", "Main / Parameters: Decrease channel output gain", {K::downKey, ctrl | shift}, mainScope | gridScope},
    Definition {"channelPanLeft", "Main / Parameters: MIDI pan left (CC10)", {K::leftKey, ctrl}, mainScope | gridScope},
    Definition {"channelPanRight", "Main / Parameters: MIDI pan right (CC10)", {K::rightKey, ctrl}, mainScope | gridScope},
    Definition {"channelMute", "Main / Parameters: Toggle MIDI channel mute", {'M', shift}, mainScope | gridScope},
    Definition {"channelSolo", "Main / Parameters: Toggle MIDI channel solo", {'S', shift}, mainScope | gridScope},
    Definition {"masterGainUp", "Main / Parameters: Increase master output gain", {'+', 0}, mainScope | gridScope},
    Definition {"masterGainDown", "Main / Parameters: Decrease master output gain", {'-', 0}, mainScope | gridScope},
    Definition {"page1", "Instrument: Project and instrument", {K::F1Key, 0}, 2},
    Definition {"page2", "Instrument: Samples", {K::F2Key, 0}, 2},
    Definition {"page3", "Instrument: Zone parameters", {K::F3Key, 0}, 2},
    Definition {"page4", "Instrument: Modulation by destination", {K::F4Key, 0}, 2},
    Definition {"page5", "Instrument: Modulation by source", {K::F5Key, 0}, 2},
    Definition {"page6", "Instrument: Library and export", {K::F6Key, 0}, 2},
    Definition {"nextPage", "Instrument: next page", {K::tabKey, ctrl}, 2},
    Definition {"prevPage", "Instrument: previous page", {K::tabKey, ctrl | shift}, 2},
    Definition {"importAudio", "Instrument: import samples", {'I', alt}, 2},
    Definition {"undo", "Instrument: undo", {'Z', ctrl}, 2},
    Definition {"redo", "Instrument: redo", {'Y', ctrl}, 2},
    Definition {"redoAlt", "Instrument: redo (alternate)", {'Z', ctrl | shift}, 2},
    Definition {"copyReport", "Instrument: copy report", {'C', ctrl | shift}, 2},
    Definition {"duplicate", "Instrument: duplicate zone", {'D', ctrl}, 2},
    Definition {"copyZone", "Instrument: copy zone", {'C', ctrl}, 2},
    Definition {"pasteZone", "Instrument: paste zone", {'V', ctrl}, 2},
    Definition {"previousProgram", "Instrument: Previous project program", {K::upKey, ctrl | shift}, 2},
    Definition {"nextProgram", "Instrument: Next project program", {K::downKey, ctrl | shift}, 2},
    Definition {"previousBank", "Instrument: Previous project bank", {K::upKey, ctrl | alt}, 2},
    Definition {"nextBank", "Instrument: Next project bank", {K::downKey, ctrl | alt}, 2},
    Definition {"previousZone", "Instrument: Previous zone", {K::upKey, ctrl}, 2},
    Definition {"nextZone", "Instrument: Next zone", {K::downKey, ctrl}, 2},
    Definition {"defaultMods", "Instrument: Add default modulators", {K::insertKey, ctrl}, 2},
    Definition {"renamePreset", "Browser: rename preset", {K::F2Key, 0}, 8},
    Definition {"newFolder", "Browser: new folder", {'N', ctrl}, 8},
    Definition {"browserMenu", "Browser: context menu", {K::F10Key, shift}, 8},
    Definition {"reset", "Reset parameter / browser parent", {K::backspaceKey, 0}, 79},
    Definition {"exportReport", "Export: copy report", {'C', ctrl}, 32},
    Definition {"deleteMapLocation", "Main / Parameters: clear bank or program", {K::deleteKey, 0}, 65},
    Definition {"deleteNote", "Notes: delete note assignment", {K::deleteKey, 0}, 4},
    Definition {"deletePreset", "Browser: delete preset", {K::deleteKey, 0}, 8},
    Definition {"deleteInstrumentItem", "Instrument: delete sample, zone, modulator, bank or program", {K::deleteKey, 0}, 2},
    Definition {"insertInstrumentItem", "Instrument: add zone or modulator", {K::insertKey, 0}, 2},
    Definition {"auditionOrLoad", "Instrument: audition sample / load stored program", {K::spaceKey, 0}, 2}
};
inline Chord fromKey (const K& key)
{
    int code = key.getKeyCode();
    int mods = key.getModifiers().getRawFlags() & modifierMask;
    // Layout-independent printable plus/minus, including the numeric keypad.
    if (!(mods & (alt | ctrl | command))) {
        if (code == K::numberPadAdd || key.getTextCharacter() == '+') return {'+', 0};
        if (code == K::numberPadSubtract || key.getTextCharacter() == '-') return {'-', 0};
    }
    // Some Windows control-key messages use ASCII control codes for letters.
    if ((mods & (ctrl | command)) && (code == 14 || code == 19)) code += 'A' - 1;
    if (!(code >= K::F1Key && code <= K::F12Key) && code >= 'a' && code <= 'z') code -= 'a' - 'A';
    return {code, mods};
}
inline K toKey (Chord chord)
{
    auto character = chord.code >= K::F1Key && chord.code <= K::F12Key ? 0
                   : chord.code >= 'A' && chord.code <= 'Z' ? chord.code + 'a' - 'A'
                   : chord.code >= 32 && chord.code <= 126 ? chord.code : 0;
    return K (chord.code, juce::ModifierKeys (chord.mods), static_cast<juce::juce_wchar> (character));
}
inline juce::String name (Chord chord) { return chord == disabledChord ? juce::String ("Disabled") : toKey (chord).getTextDescription(); }
inline int indexOf (const char* id)
{
    for (size_t i = 0; i < definitions.size(); ++i)
        if (juce::String (definitions[i].id) == id) return static_cast<int> (i);
    return -1;
}
inline bool isFunctionKey (int code) { return code >= K::F1Key && code <= K::F12Key; }
inline bool assignable (Chord chord, int row)
{
    if (chord == disabledChord) return true;
    if ((chord.mods & ~modifierMask) != 0) return false;
    // The existing command defaults are valid, including the few reserved navigation chords.
    if (row >= 0 && chord == definitions[static_cast<size_t>(row)].original) return true;
    // Modified navigation may be exchanged. Bare navigation and native text keys remain reserved.
    for (const auto& entry : definitions) if (chord == entry.original && chord.mods != 0
        && !((chord.mods == ctrl || chord.mods == command || chord.mods == (ctrl | shift))
             && chord.code >= 'A' && chord.code <= 'Z' && juce::String("ACVXYZ").containsChar(juce::juce_wchar(chord.code)))) return true;
    if (chord.code == K::F4Key && (chord.mods & alt)) return false;
    if (isFunctionKey (chord.code)) return true;
    const bool letter = chord.code >= 'A' && chord.code <= 'Z';
    // Shared mixer commands formerly confined to Main retain their existing
    // plain-letter customizations. Default Mute/Solo now use Shift.
    if(row>=0 && chord.mods==0 && (letter || chord.code=='+' || chord.code=='-')) {
        const auto& def=definitions[static_cast<size_t>(row)];
        if(def.scope==(mainScope|gridScope) && (def.original.mods==0
            || juce::String(def.id)=="channelMute" || juce::String(def.id)=="channelSolo"
            || juce::String(def.id)=="mainPrevChannel" || juce::String(def.id)=="mainNextChannel")) return true;
    }
    const bool printable = chord.code >= 33 && chord.code <= 126;
    const bool navigation = chord.code==K::upKey || chord.code==K::downKey || chord.code==K::leftKey || chord.code==K::rightKey
        || chord.code==K::pageUpKey || chord.code==K::pageDownKey || chord.code==K::homeKey || chord.code==K::endKey;
    if (navigation && (chord.mods & (alt | ctrl | command))) return true;
    if (!printable || chord.mods==0) return false;
    // Protect ordinary native text editing.
    if ((chord.mods == ctrl || chord.mods == command || chord.mods == (ctrl | shift)) && letter
        && juce::String ("ACVXYZ").containsChar (static_cast<juce::juce_wchar> (chord.code))) return false;
    return true;
}
class Settings
{
public:
    Settings() { reset(); }
    void reset() { for (size_t i = 0; i < values.size(); ++i) values[i] = definitions[i].original; }
    Chord get (int row) const { return values[static_cast<size_t> (row)]; }
    Chord get (const char* id) const { const auto row = indexOf (id); return row >= 0 ? get (row) : Chord {}; }
    juce::String hint (const char* id) const
    {
        const auto chord = get (id);
        return chord == disabledChord ? juce::String {} : name (chord);
    }
    int searchNext (Chord chord, int current) const
    {
        if (chord == disabledChord) return -1;
        const int count=static_cast<int>(values.size());
        for(int i=1;i<=count;++i){const int row=(current+i+count)%count;if(values[static_cast<size_t>(row)]==chord)return row;}
        return -1;
    }
    int assigned (Chord chord, int scope = 127) const
    {
        if (chord == disabledChord) return -1;
        for (size_t i = 0; i < values.size(); ++i) if ((definitions[i].scope & scope) && values[i] == chord) return static_cast<int> (i);
        return -1;
    }
    int original (Chord chord, int scope = 127) const
    {
        for (size_t i = 0; i < definitions.size(); ++i)
            if ((definitions[i].scope & scope) && definitions[i].original == chord) return static_cast<int> (i);
        return -1;
    }
    juce::String change (int row, Chord chord)
    {
        if (! juce::isPositiveAndBelow (row, static_cast<int> (values.size()))) return "Select a command first";
        if (! assignable (chord, row)) return "Reserved or unsupported shortcut";
        const int conflict = assigned (chord, definitions[static_cast<size_t> (row)].scope);
        if (conflict >= 0 && conflict != row)
            return "Shortcut already used by " + juce::String (definitions[static_cast<size_t> (conflict)].name);
        values[static_cast<size_t> (row)] = chord;
        return {};
    }
    // Returns false for a former shortcut that has been disabled or moved.
    bool translate (const K& input, int scope, K& output) const
    {
        const auto chord = fromKey(input);
        const int row = assigned(chord, scope);
        if (row >= 0) {
            const auto originalChord = definitions[static_cast<size_t>(row)].original;
            output = originalChord == chord ? input : toKey(originalChord);
            return true;
        }
        if (original(chord, scope) >= 0) return false;
        output = input; return true;
    }
    static juce::File file()
    {
        return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
            .getChildFile ("Lo-lo").getChildFile ("LSFX").getChildFile ("shortcuts.xml");
    }
    static Settings load (const juce::File& location = file())
    {
        Settings result;
        auto xml = juce::XmlDocument::parse (location);
        if (xml == nullptr || ! xml->hasTagName ("SHORTCUTS")) return result;
        const int version=xml->getIntAttribute("version",1);
        const bool legacy=version<2;
        std::array<bool, definitions.size()> stored{};
        for (auto* child = xml->getFirstChildElement(); child != nullptr; child = child->getNextElement())
        {
            if (! child->hasTagName ("KEY")) continue;
            const int row = indexOf (child->getStringAttribute ("id").toRawUTF8());
            if (row < 0) continue;
            if (! child->hasAttribute ("code") || ! child->hasAttribute ("mods")) return Settings {};
            Chord chord {child->getIntAttribute ("code"), child->getIntAttribute ("mods")};
            // Old saved defaults are not custom assignments; move program
            // navigation to Ctrl+Alt so Ctrl alone selects MIDI in both views.
            if(legacy && ((row==indexOf("gridPrevProgram") && chord==Chord{K::upKey,ctrl})
                       || (row==indexOf("gridNextProgram") && chord==Chord{K::downKey,ctrl}))) continue;
            // TEST11 saved the old bare M/S defaults explicitly. Migrate only
            // these defaults; preserve disabled and custom assignments.
            if(version<3 && ((row==indexOf("channelMute") && chord==Chord{'M',0})
                         || (row==indexOf("channelSolo") && chord==Chord{'S',0}))) continue;
            if (! assignable (chord, row)) return Settings {};
            result.values[static_cast<size_t> (row)] = chord;
            stored[static_cast<size_t> (row)] = true;
        }
        // Validate the completed snapshot, so swapped keys load correctly.
        for (size_t i = 0; i < result.values.size(); ++i)
            for (size_t j = i + 1; j < result.values.size(); ++j)
                if ((definitions[i].scope & definitions[j].scope) && result.values[i] == result.values[j] && result.values[i] != disabledChord) {
                    if (stored[i] && !stored[j]) result.values[j] = disabledChord;
                    else if (!stored[i] && stored[j]) result.values[i] = disabledChord;
                    else if(legacy) {
                        // Scope expansion may collide with a previously valid
                        // grid-only assignment. Prefer a custom chord over a
                        // default, then the earlier command; disable only the loser.
                        const bool customI=result.values[i]!=definitions[i].original;
                        const bool customJ=result.values[j]!=definitions[j].original;
                        if(!customI && customJ) result.values[i]=disabledChord;
                        else result.values[j]=disabledChord;
                    }
                    else return Settings {};
                }
        return result;
    }
    bool save (const juce::File& destination = file()) const
    {
        juce::XmlElement xml ("SHORTCUTS");
        xml.setAttribute("version",3);
        for (size_t i = 0; i < values.size(); ++i)
        {
            auto* child = xml.createNewChildElement ("KEY");
            child->setAttribute ("id", definitions[i].id);
            child->setAttribute ("code", values[i].code);
            child->setAttribute ("mods", values[i].mods);
        }
        if (destination.getParentDirectory().createDirectory().failed()) return false;
        return destination.replaceWithText (xml.toString());
    }
private:
    std::array<Chord, definitions.size()> values {};
};
}
