# LSFX development history (historical TEST builds, not current instructions)

## 0.99.6 — 2 December 2026

Promotes TEST16 to stable release packaging; see [0.99.6 release notes](RELEASE_NOTES_0.99.6.md). TEST13/14 used an intermediate post-mix LP design, replaced by per-voice LP in TEST15 and the original exponential cutoff scale in TEST16. The HP remains a separate channel filter.

## 0.99.5 — 30 November 2026

Includes the four independent Keyboard themes and 66 contextual shortcut assignments, with corrected shortcut current-row accessibility and main Tab order. About and both guides updated.

## 0.99.4 — 29 November 2026

Adds persistent independent Standard/Keyboard navigation in general parameters and editor pages F3–F5, and an accessible contextual shortcut editor. No changes to the synthesis, sample import/export or serialization implementation. Windows build and NVDA validation pending.

## 0.99.3 — 29 November 2026

Promotes TEST57, confirmed working by the user. Release metadata, About and both current user guides updated; no synthesis, routing, conversion or serialization changes. [Historical TEST57 README](TEST57-README-archive.md).

## TEST57 — Universal main export and map transfer

Alt+E or Export in the main view opens four items: SoundFont, 24 bit; SoundFont, 16 bit; LSFX Instrument Project; Current program as SFZ. The first is selected initially. F6 retains its independent two-depth SF2 menu and individual SFZ export. Main project export takes a snapshot of the resolved MIDI address map and imports the actual source presets (SF2, SFZ or embedded instrument project), including remapped addresses, into a self-contained `.lsfx-instrument` with shared audio. The active program of the selected MIDI channel becomes the working draft where available. Current program as SFZ exports only that channel's mapped instrument into a new named folder containing one SFZ and Samples. Cross-format conversion and editable import may approximate unsupported opcodes, generators and modulators. A confirmation precedes export; Ctrl+C copies the report, including omissions and warnings. Entirely unavailable SFZ programs are omitted without shifting other addresses. Sources are read again from disk; changes to source files after loading may affect results. Channel mixer, processing and routing are not baked into instrument projects. Original mapped sources cannot be overwritten by main export; SFZ export requires a new destination folder. Escape requests cancellation; long sample reads or archive writes may finish before cancellation takes effect, but the project file is installed only after the final cancellation check.

F1 Import current LSFX map copies the main map into a new independent editable project, asking before replacing existing editor contents and again if import warnings occur. It lands in F6 with the selected channel's mapped program loaded if available, otherwise the first retained program. Ctrl+Shift+C copies the import report; Escape requests cancellation while importing. The playback map and previously saved projects are unchanged. Ctrl+S saves the independent project; Alt+O can play it directly as in TEST56. The `.lsfx` preset continues to be a small link map. Existing 24-bit precision, project format v5 and SF2 splitting are unchanged. Windows/NVDA verification is pending.

## TEST56 — Direct autonomous projects and large libraries

Alt+O accepts SF2, SFZ, `.lsfx` link presets and `.lsfx-instrument` self-contained libraries. The preset browser lists both LSFX file types. A project loads its committed bank/program map directly (or the draft if no programs have been committed), preserving the native SF2/SFZ format per instrument. Native SF2 project playback uses a virtual FluidSynth bank with shared decoded PCM; SFZ uses sfizz with private temporary files reconstructed from the project. No intermediate whole-library SF2 is required. Main presets and REAPER state still reference source paths; they do not embed project audio. The project remains independent of original sample files. Save and reopen in the editor to modify its contents.

Editor sample/zone counts use dynamic storage within integer/index and allocation limits; the old 16,384 samples, 4,096 zones per instrument, 32,768 library zones and 100 million frame limits are removed. A single embedded audio file is still limited to about 2 GiB; the sequential archive supports aggregate sizes above ZIP/RIFF limits. XML manifest size remains bounded (512 MiB). RAM, temporary disk, sample decoding and engine constraints still apply. Library information reports mapped programs and source file bytes in the main view, and unique embedded bytes, decoded frames, zone/modulator counts and raw PCM estimates in F6; these are not exact RAM or export-capacity predictions.

The existing export depth menu remains unchanged. If single-SF2 export exceeds a recognized RIFF or table capacity, both main and F6 export offer to split the library into a new `<name>_Parts` directory, with `Part_N.sf2` and a relative-path `.lsfx` preset. Every part preserves MIDI addresses. Open the linked preset with Alt+O. Keep the directory together. A single preset that cannot fit is reported rather than silently truncated. Export builds in a temporary location and publishes only after success; Escape cancels the F6 SF2 export/split. Other editor jobs retain their existing behavior. Dynamic sample loading and fully streamed editor decoding are not implemented. Full Windows/host and NVDA validation is pending.

## TEST55 — Shared export resolution menu

One accessible popup for both SF2 export commands, replacing the separate Shift shortcuts.

## TEST54 — SF2.04 PCM24 and conversion improvements

Native 24-bit import, editable preview and both SF2 export paths; selectable 16-bit fallback. Improved naming, velocity and pitch-bend conversion, sample sharing and diagnostics.

# LSFX 0.0.1 TEST26.1

TEST26.1 applies a targeted FluidSynth 2.6.2 patch to the Windows dependency via a vcpkg overlay. The non-VLA fallback macro previously failed to parenthesize its length expression before multiplying by element size. In the 16-group mixer this can underallocate the temporary pointer array, corrupting the stack on first render. Windows verification is mandatory before distribution. No changes to the LSFX DSP, routing, or accessibility behavior relative to TEST26.
Experimental accessible VST3 instrument for REAPER. TEST26 enables the SF2 multigroup validation build by default, including the six per-channel compressor controls and independent stereo routing for both formats. Alt+O opens the file dialog directly and returns to the originating control. Native file dialogs have an explicit owner and return focus asynchronously with a fresh accessibility focus event. TEST25 added a stereo-linked 1176-inspired parallel compressor for each MIDI channel. TEST24 removes standalone speech fallbacks, restores focus across editor sessions and import dialogs, and adds SFZ instrument gain per virtual program. TEST23 added direct SF2/SFZ program import, mixed SF2/SFZ playback and multiple SFZ sources in the virtual map. FluidSynth uses isolated audio groups in the default TEST26 build; the previous stereo renderer remains an explicit recovery build. SFZ uses sfizz 1.2.3 with independent active MIDI-channel instances. The existing plugin identifier and XML state tag remain unchanged. Earlier TEST sections below are historical.

Open SF2 or SFZ using the existing editor. SFZ samples must remain in their original relative locations. Bank and Program controls are available even when the map is empty or an SFZ is loaded. In REAPER's generic parameter UI, SF2 interpolation is Linear / Fourth order (default) / Seventh order; SF2 effects are Off (default) / Reverb / Chorus / Both. These settings and the instrument path persist in state. Existing TEST1 states without the new fields use the lighter defaults. Each active SFZ instance uses 128 voices; the shared SF2 synth uses 256 voices; see TEST6 controls below. SF2 idle bypass now waits for no active voices and two seconds below -100 dBFS on both pre-master dry/native-wet and final effects signals; it works with effects enabled and ignores MIDI clock/active sensing. CPU improvement is not measured yet.

Build: push to main and download TEST26.1 Windows x64 artifact from Actions. The workflow uses JUCE, FluidSynth via vcpkg and recursively fetched sfizz sources. See TESTING.md and THIRD_PARTY.md. Experimental build, not verified on Windows in the authoring environment.

TEST4: retains the TEST3 duplicate cxxopts alias fix and patches the pinned sfizz MSVC runtime to /MD (and /MDd in Debug), matching JUCE and vcpkg static-md. Also normalizes nested sfizz targets and saves build logs even on failure. DSP and editor behavior are unchanged from TEST2.

TEST5: fixes the sfizz license filename in packaging (LICENSE, not LICENSE.md), and records packaging logs. No DSP changes.


## TEST6 - accessible parameter grid

On initial editor entry, focus is requested for Open SF2 or SFZ. The Parameters button immediately follows it. Alt+L opens/focuses the grid, Alt+V focuses its value, Esc or Alt+C closes it. Alt+O (Open), Alt+M (MIDI channel), Alt+K (Bank), Alt+P (Program), Alt+G (Master output gain) focus the named main control without activating it. Alt+A executes Panic; Alt+S announces status without a separate control.

Browse: Up/Down select adjacent parameters; Left/Right and Page Up/Down move five rows; Home/End first/last parameter. Type a letter to select the next matching name (Shift reverses). Enter or Tab goes to the value slider. In the value slider, Up/Down changes the value; Left/Right chooses step 1, 5, 10, 15 or 20; Page Up/Down changes numerical values by step times 40. Enumerated settings and channel selection always change by one. Home/End select the first/last parameter even in value mode. Alt+Home/End set minimum/maximum. Enter returns to the grid; Alt+Up/Down or Alt+Page Up/Down can also edit from the grid. Backspace resets generator offsets or the common engine settings when editing; it does not reset arbitrary CCs. Main output gain uses the same step behavior.

SF2: output gain, selected channel, interpolation, effects, MIDI volume/pan/expression/modulation/FX sends, and per-channel generator offsets for filter, AHDSR, tuning and modulation. Offsets are additive native SoundFont units, not absolute zone values. Zero offset preserves the instrument's programmed values. Some changes affect newly triggered notes; effects sends require effects enabled.

SFZ: output gain, live sample quality and CCs explicitly labeled by the instrument. The loader queries the initial CC values through sfizz's read-only OSC interface before publishing the synth. If a query is unavailable the value is shown as Instrument default (not read), not guessed. An explicit edit sends MIDI CC, and the file is never rewritten. Unlabeled opcodes and keyswitches are not yet a complete instrument editor. SFZ remains single instrument on MIDI channel 1.

State version 3 retains old gain, quality, effects, file and programs. Explicit grid CC and generator edits are saved in the project/preset and restored on load or sample-rate change. Incoming MIDI changes update display; only explicit editor overrides are saved, so MIDI sequences continue to drive their own events. Opening another file starts with its own defaults. No change to tested dependency/packaging fixes; no extra scan of all controls each audio block unless an edit is pending. Dynamic CCs/generator offsets are internal controls, not individual host automation parameters yet.

## TEST8 - Windows compile fix

Defines NOMINMAX and protects standard min/max calls from Windows macros. No DSP or UI behavior changes from TEST7.

## TEST7 - GS-style effects, output stage and CPU diagnostics

Effects is now a global switch for either engine. The independent Delay level controls a separate stereo/ping-pong master delay (default off). Eight GS-named reverb types: Room 1/2/3, Hall 1/2, Plate, Delay, Panning Delay. Eight GS-named chorus types: Chorus 1/2/3/4, Feedback Chorus, Flanger, Short Delay, Short Delay with Feedback. Names follow Roland GS; these are LSFX approximations, not exact Sound Canvas algorithms or full GS macro SysEx emulation. SF2 Room/Hall/Plate and Chorus 1-4 use FluidSynth and native per-channel CC91/93 sends. Other variants and independent delay are master inserts; SFZ uses a JUCE reverb and LSFX master delay/modulation, in addition to the SFZ instrument's own internal effects. No per-channel send for these master effects yet. Reverb Delay/Panning Delay use the shared delay time/feedback; Short Delay variants are 35 ms. Chorus rate/depth apply to modulation types, feedback applies to Feedback Chorus, Flanger and Short Delay with Feedback only. Reverb damping, width and time scale apply to Room/Hall/Plate. Defaults are LSFX settings, not Roland numeric presets. All new global parameters are exposed to the host and saved in XML version 4; Backspace resets them in the value editor. Existing states receive defaults.

The final stereo stage is adapted from LJuno-116 0.99.67: peak-linked Glue (1 ms attack, 4 ms release, threshold 0.055, ratio 2:1, gain 0.4), historical soft limiter (0.98 threshold, 0.15 slope), then master gain times 2. An adjustable input trim (0 to +24 dB, default +12 dB) compensates for FluidSynth's low internal level; also applied to SFZ. Soft limiter is not a brick-wall ceiling: high trim/output gain can exceed 0 dBFS. Adjust gain as needed. New output stage changes loudness and dynamics of previously saved projects.

SF2 rendering skips only after no active voices and two seconds below -100 dBFS before the output stage; notes, MIDI controls, patch/effect changes wake it. SFZ keeps rendering because its trigger and internal effect semantics differ. Panic resets local effect state and releases SF2 sustain/sostenuto, then all sounds off; does not explicitly clear FluidSynth native effect buffers. If a MIDI block is lost during engine swap, a panic is requested to avoid stuck notes. Read status reports active engine voices, SF2 idle sleep and cumulative dropped engine-swap blocks. These diagnostics help isolate persistent CPU spikes; the actual root cause is not yet confirmed. No change to the working Windows dependency configuration. Tests/OutputStageTest.cpp is a standalone C++17 regression test for the new stage/delay; tested at 44.1/48/96 kHz. Full Windows build and REAPER behavior still need validation.

## TEST9 - focus, bounded grid, incremental search, output level

The initial focus request now follows LJuno's delayed native-peer readiness approach. It does not force focus out of the host FX chain or away from an already focused editor child; the editor root and title are ignored by accessibility. The grid is prepared before its focus transfer, and the destination is revealed before hiding the old panel. Leaving Parameters through an accelerator goes directly to the requested main control. The file chooser callback no longer forcibly steals focus after returning. Native popup keys remain native. Alt editing uses the actual originating control for its announcement; the timer no longer rewrites unchanged values. Read-only slider text boxes were replaced by visual readouts, leaving one accessible slider per value.

Grid navigation uses eight rows per column, two visible columns per page; borders stop navigation like LJuno rather than wrapping. Up/Down stays within the column, Left/Right moves to the same row of the previous/next column if it exists. Page Up/Down moves five within the column. Home/End go to the first/last parameter of the current column; Ctrl+Home/End go to the first/last parameter of the full grid. Type a prefix within one second to search label/word starts (LJuno's search helper), repeat a single letter to cycle, Shift reverses. The painted grid shows the selected cell and supports mouse selection; the accessible native selector remains the single grid control.

In Value, Up/Down changes the value, Left/Right selects step, Page Up/Down changes numerical values by 40 times the selected step, Home/End sets minimum/maximum. Alt+arrows, Alt+Page and Alt+Home/End perform the same edits directly from Grid without changing focus. The main Output gain slider supports the same step, page and boundary keys, also with Alt. Existing choice settings still advance one option at a time. Backspace resets supported parameters from Grid or Value. Esc closes the grid, native host Escape is not intercepted on the main panel.

The output stage provides an additional factor of 2 (6.02 dB below the final knee) for both SF2 and SFZ, after the existing Glue and master gain. A continuous sample-level soft ceiling starts at 0.90 and approaches 0.999 in either polarity. It is not a true-peak limiter. Existing parameter IDs, gain range, defaults and state format stay unchanged; previously saved projects also sound louder. No changes to the engines, FX, CI dependencies or runtime linking. Standalone C++ output/delay and incremental search tests passed locally; Windows build and actual focus/Alt-key handling in REAPER/NVDA must still be tested.

## TEST10 - VST3 multichannel MIDI Program Change

JUCE 8.0.12's default MIDI mapping has 130 entries per channel (CC, pressure, pitch bend) but no entry for Program Change; its controller lookup lacks the bound check for index 130. LSFX patches the pinned wrapper at configure time, appending sixteen mappings without renumbering existing CCs and providing 16 input-channel units and their 128-program lists for standard VST3 host delivery. Both host paths route to the same MIDI event at its supplied offset. Numeric host program names are bank-independent, while LSFX's editor displays the loaded SF2 preset names. Program numbers are zero-based. SF2 events at identical timestamps are processed as SysEx, bank select, program change, then other events to handle VST3's separate controller queues and event lists. No changes to the sound engines, grid or gain from TEST9. Read status now reports received MIDI program changes and the last channel/program (counts received events, not necessarily successful selection). Wait until the file is loaded before starting playback; events arriving before the engine is ready are not replayed. REAPER delivery and Windows compilation require validation.

## TEST11 - grid selection and MIDI effects reception

The grid now captures the selected ComboBox ID before editing its item texts and synchronizes the label with the same ID afterwards. JUCE otherwise returns -1 for the selection when the displayed text differs from the updated item's text. This affected all value edits, not just Alt keys. No native keyboard hook is used. Alt+Home and Home in Value mode set the maximum; Alt+End and End in Value mode set the minimum, matching LJuno. Plain Home/End in Grid remain first/last. Output gain uses the same maximum/minimum convention.

MIDI effects reception (Follow MIDI, default; Manual) is a new persisted host parameter. Loading a new SF2 with Follow MIDI and Effects Off starts with Both. Incoming nonzero CC91/93 enable their native effect when following MIDI (unless XG has explicitly switched that effect off). The send value is always passed to FluidSynth, on its original channel. MIDI GM/GS/XG resets initialize the supported global effect settings in Follow MIDI. Roland DT1 GS messages with a valid checksum can select reverb/chorus macros, character, levels, time/depth/rate/feedback and basic delay settings; GS part sends use the default GS part/channel mapping. Yamaha XG supports common reverb/chorus types, off, return levels, and multipart sends using the default part/channel mapping. Universal master volume and GS/XG master volume are applied in a separate MIDI gain stage (not the user Output gain parameter). These are translations to LSFX's effects, not exact hardware algorithms. Manual mode preserves manually set global FX parameters; CC sends, master volume and native FluidSynth MIDI messages are still received. Existing SFZ playback is unchanged. Unsupported manufacturer-specific messages continue to be handed to FluidSynth; full GS/XG emulation, separate delay/phaser sends, arbitrary part remapping, insert effects and all parameter addresses are not implemented. The existing custom master effects still do not have per-channel sends. MIDI FX values update the actual parameters without sending host automation gestures from the audio thread. The UI reads them and state version 5 saves the global parameters. Note/CC/program ordering within equal host timestamps now places non-note controllers before notes. Original ordering of multiple RPN/NRPN sequences at the same timestamp cannot be reconstructed from separate VST3 parameter queues. The native engine still has internal rendering block granularity.

Read status adds counters for CC91, CC93, SysEx and applied supported FX/master SysEx. If counters stay at zero, check MIDI event delivery from the host. The standalone Tests/MidiEffectsTests.cpp covers decoding, not actual host delivery. Tests/GM-FX-reception.mid exercises program, CC sends and GS effect type/level changes. The Windows build, actual keyboard behavior and audible result require validation in REAPER.

## TEST12 - channel 10 balance and keyboard-only commands

SF2 channel 10 trim is a persisted host parameter (-12 to +12 dB, default +3 dB). This is an LSFX calibration choice, not a GM/GS requirement. Native FluidSynth defaults measured locally are CC7=100, CC11=127 and CC10=64 on both channels 1 and 10; no CC or note velocity is artificially increased. FluidSynth uses sixteen dry audio groups with one shared native effects group. The dry channel 10 is mixed with a smoothed trim before the master stage; native reverb/chorus sends are not boosted. The remaining channels and SFZ are unchanged by this trim. At 0 dB all dry groups are mixed directly, without the additional channel-10 scratch pass. The extra group buffers may increase active CPU slightly; no extra synthesis instance or audio-thread allocations. The default native gain is explicitly 0.2. SF2 master dynamics offers LJuno Glue (original default) or Linear (soft ceiling) for transient and balance comparisons; the latter preserves low-level gain and final peak protection while bypassing Glue compression and its intermediate limiter. SFZ always retains its previous output stage. New parameter IDs are appended, old state receives defaults; choosing 0 dB and LJuno Glue restores the TEST11 mix behavior. GS part level and XG multipart volume now feed CC7 on the default corresponding channel, including channel 10. Other proprietary drum setup parameters are not fully emulated. Alt+S now speaks current status plus diagnostic counters, including channel 10 CC7, CC11 and bank/program; it does not open a dialog. Alt+A immediately silences voices (Panic) without moving focus. Neither command has a main-panel button. After the native file chooser closes, focus is explicitly restored to Open SF2 or SFZ when the plugin peer is active, with a bounded return request; the filename and loading result are announced when that control retains focus. User navigation takes priority. The Windows/NVDA focus behavior requires testing.

## TEST13 - SoundFont reference calibration

Scoring Synth 1.3 by Chmaha is the reference for the design (unity internal gain, independent native sends, no obligatory master compressor). No JSFX source or sample data is incorporated. FluidSynth gain is 1.0; new instances have master gain 0 dB, input trim 0 dB, drum trim 0 dB, and SF2 master dynamics Reference (unprocessed). Reference does not clamp finite float peaks: lower Output gain if the host clips. Linear (soft ceiling) preserves the low-level unity slope and adds only sample peak protection. LJuno Glue remains available with stereo detector, 1 ms attack, 4 ms release, 2:1 ratio, unity low-level slope and threshold translated to 0.275 for the new gain scale; the historical limiter and final ceiling remain in that mode. SFZ retains its previous final-stage algorithm, but shared defaults for gain, trim and effect settings change for fresh instances. The channel 10 trim is optional and defaults to neutral; no velocity, SF2 attenuation or CC7/CC11 correction is imposed.

Initial effect settings inspired by Scoring Synth: native reverb room size 0.50 (Room 3 / time scale 50), damping 0.30, width 0.80, level 0.70; Chorus 2 with four voices, level 0.55, rate 0.36 Hz, depth 3.6 ms. These are matching numeric settings, not identical effect algorithms. Native MIDI is the default SF2 initial ambience profile (CC91/93 native defaults 0). Optional Scoring ambience sets initial CC91=40 on all channels; an incoming or explicitly edited CC91, including zero, takes precedence until the next MIDI reset. Profile changes only affect channels with no explicit send. Incoming MIDI and SysEx still control effects as before. Native FluidSynth effects keep their own per-voice sends; custom delay/chorus variants remain master inserts, not exact Roland algorithms. No extra reverb instances or copied JSFX DSP.

State version 7 adds the ambience parameter. Existing XML values (including old trim, gain and dynamics selections) are retained; they can sound different under the new gain staging. For a clean comparison use a fresh instance or reset the relevant controls to defaults. Existing dynamics parameter IDs and choice indices 0/1 are retained, but normalized host automation for this parameter may need re-recording because a third choice was appended. The new ambience parameter is appended after the prior host parameters.

## TEST14 - SF2 loading stability regression

Restore the single stereo FluidSynth rendering path used in TEST11: one audio group, one stereo channel pair, one native FX group, and `fluid_synth_write_float` rather than the multi-output process API. All sixteen MIDI channels remain independent. Remove channel 10 trim from the grid and DSP; its old host parameter ID and index are retained as inactive for compatibility, and state stores/restores zero. Native MIDI ambience no longer sends redundant CC91 messages on the first callback. TEST13 unity gain, neutral voice balance, FX presets and all three output dynamics modes remain. SFZ rendering and UI unchanged. The crash location has not been confirmed on Windows. Standalone `Tests/FluidStereoLoadTest.py` tests the new native stereo initialization, effects, all sixteen channels and irregular render lengths using a local FluidSynth library; it is not an actual VST3 host test.

## TEST15 - channel output gains and silent grid boundaries

The main panel places sixteen channel audio gain faders and the existing master Output gain immediately after MIDI channel. Alt+U focuses the last used channel gain (Alt+G remains master). Left/right select the adjacent channel, up/down change gain, Alt+left/right change step, Page Up/Down change by a larger amount, Home/End go to maximum/minimum, Backspace resets to 0 dB. At a boundary, there is no wrap or redundant value/step announcement. Each gain spans -60 to +6 dB, step 0.1 dB times the selected step, default 0 dB. All are separate appended VST3 automation parameters; state version 8 saves them, older state defaults to unity. SFZ still receives MIDI channel 1 only, and only gain 1 is enabled in the panel while an SFZ is loaded.

SF2 uses 16 dry stereo groups and one shared native effects group, rendered into 32 separate dry buffers and 4 separate wet buffers (fixed 1024-frame scratch allocated on the loader thread). No pointer aliasing or alternate rendering call at unity; all gains are smoothed over 5 ms. Native shared reverb/chorus return is summed unchanged, as are the original CC7/11 and FX send values. Per-channel output gain adjusts the direct signal, not the individual native wet contribution; the master gain adjusts the whole mix. Custom master effects see the adjusted sum. SFZ gain 1 is applied before the existing master effects. No changes to the SF2/SFZ synthesis settings, default dynamics, or MIDI mapping. This does reintroduce multigroup rendering; local FluidSynth tests are not proof of Windows stability.

Grid and value editor: Alt+arrows, Alt+Page Up/Down, Alt+Home/End and step changes consume boundary keys without redundant parameter writes or announcements; Home remains maximum and End minimum in editing mode.


## TEST16 - restore the stable stereo SF2 renderer

TEST15 was reported to crash on SF2 load, while SFZ still worked. Restore the TEST14 one-group/one-stereo-pair settings and `fluid_synth_write_float`; remove the experimental multigroup scratch and API calls. The exact Windows fault has not been reproduced. Keep the 16 host parameter IDs, state version 8, horizontal faders, keyboard navigation, and silent grid boundaries. In SF2 these controls temporarily adjust the channel's native initial attenuation generator offset, separately from CC7 and CC11. They are NOT post-mix audio faders: the native voice attenuation limits/modulators can affect the actual dB response, and the wet sends follow the voice level. Zero leaves the native generator untouched unless restoring an earlier user trim. The trim tracks changes to the underlying generator from MIDI reset/NRPN where detectable (an external write identical to the combined value cannot be distinguished). No special drum boost; all defaults remain 0 dB. SFZ channel 1 still uses the same smoothed audio gain as TEST15. No changes to the master stage, FX configuration, MIDI wrapper, or other UI controls.

## TEST17.1 - keyboard navigation
The channel output gain strip is a single logical Tab stop. Tab moves from MIDI channel to the last selected output, then to master Output gain. Shift+Tab reverses the sequence. Left/Right selects the adjacent output; Up/Down edits its gain. SFZ uses output 1 only; when MIDI channel is disabled, the strip is entered from Parameters. In Alt+L, Home/End select the first/last existing cell of the current eight-row column, while Ctrl+Home/End select the first/last parameter globally. Value editing, Alt shortcuts, SF2/SFZ rendering and state are unchanged. This section supersedes earlier navigation descriptions.

## TEST18 - independent stereo output routing

The main editor has two horizontal 16-channel strips between MIDI channel and Master output gain. Alt+U focuses the channel gain strip; Alt+R focuses the routing strip. Each strip is one Tab stop, with Left/Right selecting MIDI channel and Up/Down changing gain or output respectively. Routing Home/Backspace selects Main 1/2, End selects 33/34, Page Up/Down moves four choices. Alt+G focuses Master output gain. The grid's Output gain edits the selected MIDI channel's existing gain, not the master. SF2 retains TEST16's native voice attenuation trim; SFZ uses its existing channel 1 audio gain.

17 stereo VST3 buses (34 mono pins) are declared: Main 1/2 and 16 auxiliary pairs 3/4 through 33/34. Each MIDI channel selects exactly one destination; multiple channels can share it. Routes are host parameters appended after existing IDs and saved in XML version 9, defaulting to Main for older projects. Enable the corresponding host output pins and track channels; a disabled destination is silent rather than silently falling back to Main.

SF2 again uses the multigroup FluidSynth process API, with 32 separate dry planes and four separate wet planes, preallocated in the loader-owned engine and cleared for each chunk of at most 1024 samples. All dry channels are routed once, with a single native shared FX group returned to Main. For separated channels the native chorus and reverb generator sends are suppressed using negative generator offsets, preserving their CC values and restoring native offsets on return to Main. Shared FX already generated before a routing change can naturally decay on Main. The master gain, master dynamics and custom FX affect Main only. Auxiliary outputs retain stereo, channel trim and native synthesis; they bypass these shared FX and master processing. SFZ remains MIDI channel 1 only; its routing bypasses LSFX's shared FX, but any effects programmed internally in the SFZ itself are not removed.

The previous multigroup TEST15 crashed in the Windows host, so the complete Windows VST3 load and playback remain mandatory validation. Local FluidSynth regression confirms output separation, shared destinations and all-main parity with the original single-group stereo renderer, not Windows stability.


## TEST19 - grid and preset library

Alt+L now uses a non-popup keyboard navigator with the current parameter/value as its accessible label. Output gain channel N and Output routing channel N are the first two rows and follow the selected MIDI channel (SFZ: channel 1). The global Master Output Gain remains on the main panel, Alt+G. Removed the long gain/routing/grid accessibility descriptions. Home/End operate within the current column; Ctrl+Home/End operate over the entire grid. Enter or Tab reaches the value control. Alt+arrows edit as before.

- Ctrl+S: save the current named preset; if there is no existing preset, open Save As. Ctrl+Shift+S: Save As, with an explicit overwrite confirmation (Cancel is initially focused).
- Alt+B: internal preset browser, adapted from the LJuno-116 folder browser. Up/down, Page Up/Down, Home/End, initial-letter search, Enter to open a folder or load a preset, Backspace to go up, F2 rename, Ctrl+N new folder, Delete with confirmation for preset files, Shift+F10 context menu, Escape to close. Bank is now Alt+K. Tab cycles browser list, Back, Close. Unlike LJuno-116, selection alone does NOT preview: SF2/SFZ loads can be expensive and are asynchronous.
- Presets are XML `.lsfx` files in Documents/LSFX, using the existing complete plug-in state: absolute instrument path, all MIDI programs, explicit controls, gain, routing, global FX, quality and selected MIDI channel. They reference external SF2/SFZ files rather than copying samples. Existing host parameter IDs and existing project state are retained. The currently named preset is also remembered in host state.
- Per-user settings use the copied LJuno-116 PropertiesFile helper: Windows Roaming/Lo-lo/LSFX.settings; last successfully loaded preset, writable preset directory and absolute instrument path. Browser recall is anchored to the last successfully loaded preset rather than Save As.
- If a preset references a missing instrument, Retry/Cancel shows its absolute path before applying state. Retry rechecks the same path; Cancel/Escape leaves the current instrument and settings untouched. If a restored host project references a missing instrument, the same prompt is shown when the editor has keyboard focus; Cancel does not retry or discard the saved reference. Reconnect the original drive before Retry. This does not relocate individual missing samples inside an existing SFZ.

No changes to synthesis, FX or audio routing DSP in TEST19. Full Windows compilation and NVDA/REAPER behavior still require verification.

## TEST20 / TEST20.1 - SF2 recovery and load-dependent parameter grid

TEST20.1 restores the TEST19 visibility policy: only Output Gain and Output Routing are visible in Alt+L while no instrument is ready or while loading. After successful loading, SF2 exposes the complete 41 built-in rows and SFZ exposes 19 built-in rows plus its labeled CCs. Failed loads return to the two output rows. The editor rebuilds the list when the processor view revision changes. Navigation and preset functionality remain unchanged.

**Temporary SF2 stereo recovery:** the user reported another Windows host crash when loading SF2 in TEST19, whereas SFZ loaded. Revert SF2 to TEST17.1's one audio channel pair, one audio group, one effects group and `fluid_synth_write_float` stereo rendering. All 16 MIDI channels remain independent, including their native attenuation gain controls, programs and effects sends. The master processing and sound calibration are unchanged. The multigroup implementation remains in source behind `sf2MultiOutput=false` but is not executed in this build. SF2 audio is mixed to Main 1/2 only, even when a non-Main destination is stored. The routing controls and their stored values are retained, and non-Main selections are marked as stored/inactive for SF2; there is no duplicate signal at the auxiliary pins. This is a deliberate temporary limitation, not a complete multi-output fix. SFZ routing remains active. All 17 stereo VST3 buses and parameter IDs, XML format, presets and browser settings are preserved.

The Windows workflow now builds a separate `LSFXFluidSmoke` executable linked to the exact FluidSynth dependency used by the VST3. A tiny original synthetic test SoundFont is generated locally. The stereo test must pass before packaging; the separate multigroup diagnostic is non-blocking and logs the last completed native operation even if it crashes. No experimental multigroup calls are made in the recovery VST3 itself. See `fluid-stereo-smoke.txt` and `fluid-multi-smoke.txt` in the build logs. These are native tests, not a REAPER host test. The actual Windows crash location has not been confirmed. Test the recovery build in a new empty project before opening an existing session.

## TEST21 - Initialize instance
Alt+I from the main editor or parameter grid immediately silences the instance, resets all host parameters to their factory defaults, clears the current instrument and preset association, restores default channel/program and control values, and returns focus to Open SF2 or SFZ. The existing background worker disposes of sample memory and cancels superseded loads. Existing preset files and remembered paths in roaming settings remain intact. Unsaved instance changes are discarded. The mixed SF2/SFZ virtual bank architecture is not implemented in this test; the TEST20.1 single-file engine and its SF2 routing limitation remain unchanged.

## TEST22 - Virtual bank and program map
- Alt+I asks for confirmation, with Cancel initially focused. Escape/Cancel leaves the state unchanged and restores the previous focus. Initialize clears the instance and map, not preset files or roaming settings.
- Alt+K and Alt+P are available without an instrument. The map exposes 128 melodic banks (000–127), each with 128 programs (000–127), plus the native SF2 percussion bank 128 and any existing extended bank numbers. Empty locations are not allocated as sample instruments. A loaded SF2 opened normally via Alt+O maps its native bank/program addresses without renumbering. SFZ opened via Alt+O maps to Bank 000 / Program 000 on MIDI channel 1.
- Bank/Program entries announce their numeric location, preset name where applicable, and source filename with SF2/SFZ type at the end. Multiple source names are listed at the end of a shared bank. Empty slots say Empty.
- Alt+P, Enter: choose Import SF2 preset or Import SFZ instrument. For SF2, select a file in the native file chooser, choose its source bank and then its source program. Only the destination program is overwritten. For SFZ, choose an SFZ file; in this test it can be placed at any virtual address in an empty map or replace the sole SFZ at its own address. Mixed SF2/SFZ and more than one SFZ are explicitly rejected without altering the map.
- Alt+K, Enter: choose a SF2 file and then a source bank. Replaces only the destination bank, including clearing its old programs absent from the source bank. Other banks and their mappings remain unchanged. Escape cancels the file chooser or source menus.
- Every distinct SF2 path is loaded once per reconstructed FluidSynth engine, using one stereo group. A background scan reads the source catalog before selection. Import reconstructs the engine off the audio thread, so repeated edits can temporarily require memory for both the old and new engine; the catalog scan itself also loads sample data temporarily. SF2 auxiliary outputs remain stored/inactive (Main 1/2 only). No changes to the SF2 calibration. No claim of complete SFZ mixing, sample cache sharing, Windows stability or NVDA validation.
- SF2 program changes resolve the exact virtual destination and source font ID; empty slots cannot trigger another preset through native fallback. Native GS bank selection and the percussion default are retained. The SFZ map selects or silences its one instrument; it no longer forwards MIDI Program Change as an internal SFZ opcode trigger. Alt+L follows the selected mapped program; empty programs show only gain and routing.
- XML state v10 stores the original instrument path, sparse bank/program overrides (absolute source paths and original addresses), SFZ destination and channel selections. Ctrl+S / Ctrl+Shift+S retain the entire map. The preset browser checks all referenced source paths before load; Retry/Cancel are retained for missing files. Earlier states are mapped directly from their single instrument path. Alt+O replaces the map; it is not an additive import operation.
- Standalone VirtualProgramMapTest covers replacement isolation and source addresses. FluidMapSmoke loads two source files into the stable single-stereo native engine, verifies the exact source preset remains selected after virtual bank selection, checks silence for an empty program, and verifies restoration. Windows CI runs it outside the DAW before packaging. The full VST3 and keyboard workflow still require Windows/REAPER validation.


## TEST23 — Direct program import and hybrid map
- Alt+P, Enter opens the native Windows file chooser filtered to SF2 and SFZ. Selecting SF2 opens its source bank menu, then the source program menu. Selecting SFZ directly assigns that instrument to the destination bank/program. Alt+K, Enter remains SF2-only and replaces a complete bank. Escape cancels. No intermediate format menu.
- SF2 and SFZ mappings can coexist in the same bank. The filename/type remains the final source suffix. The existing sparse map and 128 melodic banks plus bank 128 remain unchanged. Alt+O still replaces the entire map. Alt+I still confirms before initialization.
- FluidSynth stays in single stereo mode and SF2 output routes remain stored but inactive. SFZ uses an independent sfizz instance for each concurrently assigned MIDI channel. SFZ gain and stereo auxiliary routing are per channel. Separate SFZ outputs bypass LSFX master effects and gain; internal effects in the SFZ file remain. In hybrid mode the native shared SF2 reverb/chorus remain separate from the shared SFZ reverb/chorus submix; global delay, custom FX and master processing run on Main. No 16-fold effect duplication. Pure SFZ uses the previous SFZ final stage; hybrid Main uses the existing SF2 master stage.
- The loader prepares at least one instance per distinct mapped SFZ path and enough copies for channels already selecting that source. Further simultaneous use of a source can request an additional instance from the background worker. Notes received before that extra copy is ready are not replayed; repeated playback after loading works. This deliberately avoids loading samples on the audio thread, but the first overlapping use of an unprepared duplicate is not guaranteed gapless. A new single-SFZ opening/first import into an empty map avoids assigning all default melodic channels to the same SFZ; coincident default addresses are moved to an adjacent empty program. In populated maps existing addresses are retained.
- SF2/SFZ note, CC, pitch and aftertouch dispatch is channel-specific. The grid uses the selected program's format and that SFZ file's labeled CCs. Empty locations expose Gain and Routing only. MIDI channel selection remains available for all formats.
- XML state v11 accepts SFZ MapEdit records as well as SF2 records; Ctrl+S/Ctrl+Shift+S persist the complete map and absolute paths. Preset browser missing-path checks continue to cover each source. An incremental import that fails retains the preceding map/engine. Imports still reconstruct the map asynchronously, temporarily retaining both old and new instrument data; sample memory sharing between different sfizz instances is not assumed. Legacy single-SFZ state is migrated without assigning all default channels to that one file.
- Six standalone C++ tests and native stereo multiple-SF2 smoke passed locally. The complete hybrid processor test, full VST3 build, keyboard workflow and real SFZ playback are **not verified locally**. Windows CI now builds an independent console executable from the same processor implementation to check mixed playback, aux isolation, simultaneous duplicate SFZ usage, state restore and initialization, using generated SF2/SFZ samples. Check hybrid-smoke-build.txt and hybrid-smoke.txt if it fails.

## TEST24 — Screen reader only, focus memory, per-program SFZ gain

- On Windows, LSFX announcements use the focused control's native UI Automation provider, without the generic JUCE speech fallback. If no provider/client is available, no separate voice speaks. Native controls remain accessible. SF2 import source banks and programs are selected in an accessible list, with arrows, Enter, Escape/Cancel, Home/End and Page Up/Down.
- Alt+K and Alt+P remember the destination MIDI channel/bank/program; after success, failure or cancel, focus returns to Bank or Program instead of Open. Bank/Program/Channel remain focusable during loading; edits are guarded. The editor remembers the last focused main/grid control, strip channel, step, and grid row per format in the processor instance, even if the host destroys/recreates the editor. Temporary dialogs restore their origin. A confirmed Alt+I intentionally resets navigation too. This is session memory, not a global preference shared between instances.
- Alt+L for an assigned SFZ contains `SFZ instrument gain` after the existing output gain and routing. Range -60.0 to +24.0 dB, step 0.1 dB, default 0.0 dB, Backspace resets to unity. This is a separate per-bank/program trim before routing and shared effects, with a 10 ms smoothing ramp for live edits. Multiple channels using the same address share its trim; different addresses remain independent even if they refer to the same file. The source SFZ is not modified. XML state version 12 saves nonzero trims; older projects default to unity. Replacing a program or bank clears only its replaced trims after a successful load. Full Open/Initialize clear all trims. SF2 rendering and routing policy remain unchanged.
- New standalone map trim reset assertions and Windows hybrid processor gain/routing/state regression checks. Windows build and actual NVDA/JAWS focus behavior still need testing.


## TEST25 — Per-MIDI-channel parallel compressor

Alt+L shows Compressor threshold, ratio, attack, release, gain and mix for the selected channel when its instrument supports the separate dry signal path. Each control announces its channel number. The ranges follow the LJuno-116 compressor model (threshold -60..0 dB; ratios 4:1/8:1/12:1/20:1; attack 20..2000 us; release 20..2000 ms; gain -36..+36 dB; mix 0..100%). The default is threshold -11 dB, ratio 4:1, attack 1000 us, release 250 ms, gain +7 dB, mix 0%. The zero mix is an exact bypass and is used by old states. This is a digital stereo-linked RMS compressor inspired by 1176 and LJuno, not a component-level emulation of a FET circuit. No external sidechain or distinct all-buttons mode.

Each channel's gain/trim is applied before its compressor and before output routing. Each channel has its own detector and envelope, so two channels assigned to the same stereo output are compressed independently and only then summed. Changing the output or virtual program does not change the channel settings. Compression on a separate output is retained, and the shared Main effects are bypassed by that separate output. For SF2 in experimental mode the native shared FluidSynth effect sends are taken before the dry compressor; the dry channel is compressed before routing. SFZ native instrument effects, if defined inside the SFZ, remain internal to the instrument. All 96 new host parameters are appended to preserve existing IDs; the six values for each channel persist in `.lsfx` presets and REAPER project state (XML version 13). Backspace resets the selected parameter; Alt+I resets all compressors.

**Normal TEST25 build:** SFZ channel compressors work in the existing isolated render path. SF2 still uses the previously stable stereo FluidSynth renderer and cannot support per-channel audio compression or separate routing until isolated audio rendering is validated. The corresponding SF2 grid rows are hidden in this build; stored/host-automated settings do not affect SF2 audio. Existing hybrid playback is preserved.

**Optional SF2 experimental build:** GitHub Actions > Build LSFX VST3 Windows x64 > Run workflow > enable `experimental_sf2_multigroup`. This compiles the full SF2 per-channel dry compression/routing path and tests it in the console hybrid smoke process before packaging a distinctly named `TEST25-SF2-experimental` artifact. The title marks it experimental. CMake equivalent: `-DLSFX_EXPERIMENTAL_SF2_MULTIGROUP=ON`. The multi-output path previously caused REAPER crashes on Windows; it is not enabled automatically. Test only in a disposable project after the isolated tests pass. No Windows host verification is claimed.


## TEST26 — SF2 multi-output validation and native focus return

The ordinary push/PR workflow enables `LSFX_EXPERIMENTAL_SF2_MULTIGROUP=ON`, and both the independent FluidSynth multigroup test and the actual hybrid processor test must pass before packaging. The new processor regression additionally checks all 16 auxiliary stereo pairs (3/4 through 33/34) and routing all channels to the same pair. SF2 compressor rows now appear for loaded SF2 programs, with the same per-channel parameters as SFZ. The SF2 dry paths are individually compressed before routing; native FX returns remain shared on Main. Previous Windows DAW crashes have not been reproduced or diagnosed; this build enables the existing experimental render path, not a confirmed fix for those crashes. Test in a new disposable REAPER project. If needed, use Actions > Run workflow and uncheck `experimental_sf2_multigroup` to build TEST26-SF2-stereo with the same accessibility fixes and SFZ compression/routing.

Alt+O opens the native file chooser immediately, including from the parameter grid; the originating control is remembered. The two file chooser constructors explicitly associate the editor as parent. On cancel, failure or import completion, the return is deferred until the native dialog closes and focus can be restored. For Bank/Program, republish accessibility focus and the selected name; after load, republish the final updated selection. No SAPI fallback. No new parameter IDs or changes to the preset format.

## 0.99.2 TEST27 — 27 November 2026
Selective lossless SF2 assembly from the committed virtual map, with Alt+E, a cancellable worker, and native reload validation. SFZ conversion remains a separate stage. No audio engine or plug-in identifiers changed.

## TEST27.1 — FluidSynth dependency update

Allow FluidSynth 2.6.3 as well as 2.6.2 in the overlay preparation script. The VLA patch still applies; no audio or export algorithm changes.

## TEST28 — hybrid SF2/SFZ export
Convert each distinct sampled SFZ into one standard SF2 preset, then merge into the mapped addresses using the TEST27 selective assembler. Explicit approximation warnings; Space activates the final OK button. No changes to playback DSP.

### TEST30

Expand host routing to 64 stereo buses including Main, retaining 16 internal MIDI groups, channel compressors, existing destination indices and the note editor draft.

### TEST31

Manual note learn, silent boundaries, direct Alt editing and experimental real SF2 per-voice routing with shared channel compressor. SFZ note DSP remains pending.

### TEST31.1

Fix installation of the FluidSynth note-routing patch using unique code anchors on a private source copy; keep the VLA fix, mandatory native tests and the TEST31 audio implementation unchanged.

### TEST31.2

Use vcpkg host-tool acquisition for Python; the Windows empty-PATH regression revealed that CMake still could not launch the interpreter.

### TEST31.3

Generate and include an in-process CMake installer for the identical ten note-routing edits, removing Python execution from the isolated vcpkg port. Preserve native audio tests and both reviewed patches.


## TEST32 — main-window navigation


- Alt+M, Alt+U and Alt+R: digits 2–9 select that MIDI channel directly; 1 cycles 1, 10–16, then 1. Gain and routing digits select the strip channel, without changing its gain or output value.
- Alt+K and Alt+P: existing native selection controls use a logical column-major grid of 16 rows per column. Up/down moves one slot within the column; left/right moves one column; Page Up/Down moves five rows within the column. Home/End selects column boundaries; Ctrl+Home/End selects whole-grid boundaries. No wrap or explicit repeat announcement at edges. Bank 128 and any existing extended banks remain accessible. Enter imports, Delete clears with confirmation, as before.
- Main-window order ends with Save preset as, Export SoundFont, About. Focus memory IDs are unchanged.
- No DSP, map format, export, SF2 patch or note mixer changes. About and complete bilingual guide updates are reserved for the final 0.99.2 release.


## 0.99.2 — 27 November 2026

TEST32 validated by the user. Bank and Program navigation now uses eight rows per column to match General MIDI instrument families. Release About, guides and package naming updated. No audio, dependency patch or serialization changes.

## 0.99.3 TEST33

- Ctrl+Alt+M manual MIDI playback reset without unloading the virtual map or altering the channel/note mixer; Follow MIDI effects return to their initial profile. Reset is processed before incoming MIDI on the audio thread.
- Existing Panic and Initialize shortcuts unchanged; added hybrid processor regression test.

## 0.99.3 TEST34

- First Instrument Editor panel (Alt+T), inserted after Export SoundFont.
- Common editor-only model with immutable, deduplicated source samples, four mapping import modes, key/velocity ranges, level, pan, pitch and undo/redo.
- Self-contained compressed `.lsfx-instrument` project; original files never edited; SF2/SFZ export to fresh destinations and explicit import into the displayed program.
- No additional DSP. Live preview, advanced zone parameters and non-destructive import of existing instruments are later stages. Full Windows host verification pending.

## 0.99.3 TEST47

SF2 loop bounds follow native FluidSynth repairs; Alt+O batches SFZ files into the first free standard map addresses, preserving existing entries.

## 0.99.3 TEST48

F1 exposes all project bank/program addresses with empty-slot editing; F6 Delete clears one program or an entire bank with confirmation and retains focus.

## TEST49 — Extended native SF2 modulation

Expanded F3/F4/F5 destinations, fixed MIDI key/velocity, contextual explicit standard defaults, preservation of additional native generator precision and nonstandard modulation records, larger model limits. See current README and TESTING.

## TEST50 — Large editable libraries

Removed aggregate sample/preview byte caps; native sfizz playback through private temporary project sample copies, additional-history-only budget, lossless sequential large project container, and large sample pool regression.

## TEST51 — Mixed editor libraries

Per-program native format, version 5 archive with working address, independent single-instrument disk import, mixed SF2 library export and individual SFZ export. Cross-format conversion warnings, native overwrite and focus restoration.

## TEST52 — Recoverable SFZ sample errors

Partial source conversion and editable import skip only typed external sample failures, preserving playable regions and program addresses; accessible copyable diagnostics, no source modification.

## 0.99.6 TEST4
Experimental Roland S-50/S-550 raw floppy import via separate reader and legacy dispatch. Existing Akai and GIG decoders retained.


## TEST5 – Mirage

0.99.6 TEST5: experimental Mirage import and automatic Program focus after Alt+O.

## TEST6 – Roland S-770

Experimental SYS-772 v2 HD first-floppy reader. Verified nine complete patches on L701_1.OUT and L701_3.OUT; five patches need unavailable companion media. Separate reader, no changes to previous decoders.
