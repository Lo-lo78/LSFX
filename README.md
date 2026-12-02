# LSFX 0.99.6 TEST16

TEST16: Original LJuno exponential LP cutoff control, -1.00 to +1.00, step 0.01.

TEST15: Per-voice LJuno LP replacement with native modulation and MIDI; independent HP unchanged.

TEST14: Independent LJuno 12 dB/oct high-pass filter per MIDI channel, zero-cutoff bypass.

TEST13: Optional per-channel LJuno low-pass filters (12/24 dB/oct), with the original sampler filter as default. TEST12 keyboard, SFZ continuity and CPU improvements retained.

2 December 2026 · Windows x64 VST3 · Lo-lo

**Accessible Multitimbral Sampler and Universal Instrument Editor**

LSFX brings the programmable multitimbral sampler workflow to REAPER, with keyboard and screen-reader access. It combines native SoundFont synthesis through FluidSynth and SFZ synthesis through sfizz, a modular MIDI map and a six-page sample and instrument editor. Use it as a performance instrument, a library assembler, an editor or a bidirectional SF2/SFZ converter.

## Highlights

- 16 independent MIDI channels, 64 stereo outputs (Main 1/2 and auxiliary pairs 3/4–127/128), 16 stereo parallel compressors, 16 four-band stereo EQs, channel gains and shared Main effects.
- SF2 per-note output, level, pan and pitch, with assignments per virtual bank/program. SFZ has channel-level routing; per-note SFZ audio processing is not implemented.
- Combine SF2 banks, individual SF2 programs, SFZ files and autonomous LSFX instrument projects in one virtual map. The standard editor map has 129 banks of 128 programs (16,512 addresses), including empty locations.
- Native SF2.04 24-bit audio import, preview and export; 16-bit export remains available. SFZ and SF2 programs keep their native synthesis format within an editable project.
- Assemble, extract, edit and export instruments without changing original source files. Missing SFZ samples are reported and only unavailable regions are omitted where possible.
- Accessible menus, silent navigation boundaries, parameter grids, contextual modulation views and focus restoration.

## Experimental GIG import (0.99.6 TEST1.3)

Alt+O opens GIG 1/2 libraries with uncompressed PCM16/24 or losslessly compressed EWAV16 audio. Instruments are assigned to their original bank/program addresses. Stereo interleaved audio, key ranges, velocity splits (including valid custom limits), tuning and supported loops enter the existing editable SF2 zone model. Load and decoding run on the background loader. GIG playback uses RAM, not disk streaming. Import current LSFX map in the Instrument Editor and SF2 export reuse this model. Non-velocity performance dimensions are fixed to their first position; EG1 attack, decay, sustain and release are imported per zone; finite second decay is mapped to the single SF2 decay where possible. Release-trigger samples, pedal resonance switching, filters and modulation are not reproduced exactly. Compressed 24-bit GIG and GIG3 dimension tables are not supported in this test. Original GIG files are never modified. No disk images are supported.

## Keyboard theme and customizable shortcuts (0.99.5)

The default Ctrl+Alt+K switches Standard / Keyboard independently in four parameter surfaces: main Parameters (Alt+L), Instrument Editor (Alt+T) F3 Zones, F4 modulation by destination and F5 modulation by source. Preferences are stored locally, not in presets or projects. On entering a Keyboard grid, the screen reader announces Keyboard; Standard adds nothing. The original Standard navigation remains available.

In Keyboard, the 36 positions are 1234567890, QWERTYUIOP, ASDFGHJKL, ZXCVBNM. Up/Down edits the value, Left/Right changes Step, Page Up/Down makes larger adjustments, Home/End sets maximum/minimum, Backspace resets where supported, and Alt+Up/Down moves between 36-position blocks. Unused positions and boundaries are silent. Pressing a valid position again repeats its name and value. F3 selects parameters within the current zone; F4/F5 select modulator fields in row order, within the current modulation context. In F5 the source selector remains unchanged; Tab moves to the modulator grid. Ctrl+Up/Down still moves between zones; the existing project bank/program navigation remains intact.

Edit Shortcuts is available through Tab immediately before About on the main surface, and after Bank and Program in the general parameter grid, without its own shortcut. The 80 configurable assignments cover main controls, contextual navigation, Instrument Editor F1–F6 and its editing commands, and selected preset browser commands. Up/Down selects and announces a command, Enter captures a new chord, Delete disables, Alt+S finds by chord (repeat to find another context), Reset selected/Reset all restores defaults, OK saves, Cancel discards. Identical chords may coexist in distinct contexts; overlapping contexts are checked for conflicts. The native text editing, Tab, Escape, fixed Keyboard selection keys and structural grid gestures remain available. Shortcut descriptions on controls follow assignments. Shortcuts described in this guide are the defaults.

NVDA+Up reads the current command and assigned shortcut in Edit Shortcuts. About is the last main Tab control, immediately after Edit Shortcuts.

## Getting started

Extract the complete LSFX.vst3 bundle from the Windows distribution into your VST3 folder and rescan in REAPER. Insert LSFX and press Alt+O. Open an SF2, one or more SFZ files, a `.lsfx` preset or a `.lsfx-instrument` project. SF2 opens a new map; multiple SFZ files fill the first free locations in order, preserving occupied slots. Alt+K and Alt+P select bank and program; Enter imports into the selected destination, Delete clears with confirmation. Alt+M selects MIDI channel. Channel 10 initially selects bank 128/program 000 for percussion when applicable. No sample banks are bundled.

## Two native LSFX file types

| File | Contents | Use |
|---|---|---|
| `.lsfx` | Source links, map, MIDI/channel settings, routing, compressors, EQ and effects | Ctrl+S in the main view; lightweight preset |
| `.lsfx-instrument` | Embedded sample audio, native SF2/SFZ instruments, zones, modulation, working draft and committed map | Ctrl+S in the Instrument Editor, or main Export; portable editable library |

Alt+O and the preset browser (Alt+B) can open both. The autonomous project plays its committed map, or its draft if no programs are committed, without original samples or a whole-library SF2 conversion. The REAPER plug-in state and main presets remain links to source files; save the editor project explicitly. Main mixer settings are not embedded into instrument synthesis. Keep referenced files available for link presets.

## Main Export (Alt+E)

Use Up/Down and Enter; Escape cancels. The initial selection is 24 bit.

| Menu item | Result |
|---|---|
| SoundFont, 24 bit | Full mapped library in SF2.04 |
| SoundFont, 16 bit | Full mapped library in PCM16 SF2 |
| LSFX Instrument Project | Self-contained editable copy of the complete map |
| Current program as SFZ | Selected MIDI channel's program, one SFZ and its Samples folder |

Destination bank/program addresses are retained. The SF2 exporter shares identical PCM and compacts equivalent records. It can offer to split a library beyond RIFF/table capacity into multiple SF2 files and a relative-path `.lsfx` preset; keep the directory together. A single program that cannot fit is reported. Source files are protected; single SFZ export requires a new folder. Cross-format conversion and editable import can approximate or omit unsupported features; read the report and copy it with Ctrl+C. Missing/unreadable sample regions do not stop other valid regions; an entirely unavailable program is omitted without moving the others. Source files are reread from disk. No mixer or routing processing is baked into the export. Escape requests cancellation; long reads/writes may complete before it takes effect.

## Instrument Editor (Alt+T)

| Page | Purpose |
|---|---|
| F1 | Format, Bank, Program, Instrument name, New project, Import instrument, Import library, Import current LSFX map, Open project, New instrument and Close |
| F2 | Sample selection, import, audition and zone selection |
| F3 | Zone mapping, synthesis, envelopes, loops, filters and other parameters |
| F4 | Modulation by the selected F3 destination |
| F5 | Modulation by source; edits the same assignments as F4 |
| F6 | Project bank/program, commit, save, SF2 library export and individual SFZ export |

Import instrument loads a selected SF2 program or SFZ as a draft; Import library replaces the project after confirmation. Import current LSFX map transfers the main map, selecting the current channel's program in F6 if available. New project clears all in-memory programs and save target after confirmation; New instrument clears only the draft. Neither deletes saved source files. Empty locations are available for building instruments. Format may be selected freely for an empty draft; occupied programs keep their native format.

In F2/F3, Ctrl+Shift+Up/Down selects the previous/next program and Ctrl+Alt+Up/Down the previous/next bank, including empty locations. Ctrl+Up/Down changes zones in F2–F5. Uncommitted edits require confirmation when leaving. F6 Enter on Program commits the draft (confirmation if occupied); Space loads the stored program; Delete on Bank or Program clears it with confirmation. Ctrl+S saves the entire project including the draft; Ctrl+Shift+S saves as. Export SF2 library exports committed slots; its menu offers 24 or 16 bit. Export current instrument as SFZ exports the draft even before committing. Ctrl+Shift+C copies the import/export report. Preview is dry Main 1/2; SFZ uses private temporary sample copies and SF2 uses a virtual FluidSynth bank.

## Essential commands in the main view

Alt+O Open; Alt+B Preset browser; Alt+K Bank; Alt+P Program; Alt+M MIDI channel; Alt+L Parameters; Alt+U Channel gain; Alt+R Routing; Alt+G Master gain; Alt+Enter SF2 note mixer; Ctrl+Enter Panic; Ctrl+Alt+M MIDI reset; Alt+I Initialize; Alt+S Status; Alt+A About; Alt+E Export; Alt+T Instrument Editor. Ctrl+S Save preset; Ctrl+Shift+S Save As. Library information reports library counts and source sizes (not exact RAM usage). See both guides for detailed navigation.

## User guides

- [English user guide](Doc/LSFX-Guide-EN.html)
- [Guida utente italiana](Doc/LSFX-Guida-IT.html)

## Compatibility and limitations

SF2 and SFZ do not have identical synthesis semantics. Velocity curves and other conversion features may be approximate; unsupported native modulators/opcodes and structural constraints are reported. SF3, ROM samples and nonportable SF2 exports above bank 128 are not supported. 24-bit output does not recover precision lost in earlier 16-bit conversions. Projects use shared sample resources and dynamic sample/zone counts; the sequential container supports aggregate sizes above 4 GiB. Individual embedded audio files remain limited to about 2 GiB and the XML manifest to 512 MiB. RAM, temporary disk, engine limits and SF2 RIFF/table limits remain relevant. Large-file behavior near these limits is not fully validated. Dynamic sample loading is not implemented. EQ is not included. The optional SF2 stereo recovery build is diagnostic only. Older host routing automation may need adjustment if migrating from 0.99.1.

## Build and verification

This release promotes the user-validated TEST57 without changes to synthesis, routing, conversion or project serialization. Push to main and download the Windows x64 artifact from GitHub Actions. See [testing](TESTING.md), [development history](Doc/DEVELOPMENT_HISTORY.md) and [third-party and licensing notes](THIRD_PARTY.md). Plug-in IDs and project format v5 remain unchanged. Complete applicable dependency source/relinking and licence distribution obligations before publishing binaries. Original sample library licences continue to apply to exported instruments.

## Experimental Akai floppy import (TEST2)

Alt+O accepts `.td0` (normal compression, 80 cylinders, 2 sides, 5 or 10 usable 1024-byte sectors per track) and raw `.img` Akai S1000/S3000 floppies. Program addresses, keygroups, velocity ranges, signed PCM16 and sample rates are imported into the existing map and Instrument Editor; export to SF2 or LSFX Instrument Project is available. Constant-pitch flags are imported; envelope timing and one-shot release are approximations, not hardware emulation. Gain, filter and modulation laws, stereo pairing, exclusive groups, advanced TD0 compression, CD/hard disk images are not implemented. Original files are read-only.

### TEST2.1 – Akai raw images and sample-only disks
Alt+O and the Instrument Editor accept `.akai` raw floppy images directly. If an S1000/S3000 disk has no native programs, LSFX creates one playable program per sample in directory order, preserving PCM16, rate, root note and sample bounds; the keyboard mapping and envelope are generated defaults. If native programs exist, only those programs are imported. DMG and EXS are not supported. See TEST3 below for S900/S950.

### 0.99.6 TEST3 — Akai S900 / S950
Alt+O accepts raw DD/HD `.akai` / `.img` images and normal-compression TD0 images. Native S900/S950 samples are decoded into signed 16-bit WAV containers without changing their original 12-bit amplitude steps or sampling rate. Packed and predictive-compressed samples are supported. Programs are assigned consecutive Bank 000 addresses in directory order; original keygroups, soft/loud velocity splits, pitch, constant pitch, sample bounds, reverse playback and forward loops are imported. The amplitude envelope uses an approximate mapping of original settings; alternating loops, one-shot, crossfades, filter, gain and modulation laws are not hardware emulation. Missing sample references are reported and may leave silent keys; a program without any playable zone is rejected. Disks containing only samples get one generated program per sample. No multi-disk merging, advanced TD0 compression, CD-ROM, DMG or EXS support yet. The original source files are never modified.

### 0.99.6 TEST3.1 — Akai image extensions
Raw Akai floppy images also accept .ima, .dsk, .raw, .flp, .fdd, .disk, .bin, .dd and .hd. These are filename aliases only: the existing decoder validates supported DD/HD layouts or normal TD0. ISO, HFE, IMD, compressed archives and other containers are not supported.

## 0.99.6 TEST4 — Roland S-50 / S-550
Alt+O accepts raw 720 KiB Roland .out and other previously accepted raw image extensions. The reader distinguishes Roland and Akai by the header, imports patches, 12-bit PCM at 15/30 kHz, tone key maps, velocity switching, tuning and loop positions. Sub tones use their stored waveform coordinates. Eight-stage TVA, velocity mix/crossfade, one-shot and alternating loops are approximated; original TVF/LFO/output assignments are not reproduced. Roland TD0/HFE and other geometries are not supported. Extract ZIPs before import.


## TEST5 – Mirage

Experimental Mirage import: raw 440 KiB images (IMG, EDM and supported raw aliases), 8-bit PCM, Lower/Upper, four programs per sound, static paired wavesample balance, approximate tuning and envelopes. SoundProcess/HFE unsupported. Alt+O returns focus to Program after accepting a recognized file; cancellation retains previous focus.

## TEST6 – Roland S-770

Experimental SYS-772 v2 1.44 MB first-floppy import via Alt+O. PCM16 at original sample rates, Patch/Partial/Sample mapping, velocity zones, static pan and tuning, sustain loops and approximate TVA envelopes. Stereo sides remain separate panned mono zones. Only complete patches are imported; patches referencing unavailable companion-floppy data are reported and omitted at their original program addresses. Multi-disk assembly, CD-ROM, release-loop transitions, dynamic filters, modulation and exact velocity crossfades are not implemented. Existing imports and Program focus remain unchanged.

## TEST9 – Shared mixer and bank/program shortcuts

- Both Main and Alt+L: Ctrl+Up/Down selects the previous/next MIDI channel. Shift+M toggles mute, Shift+S toggles solo; + and - adjust master output (including keypad). Focus remains on the current control.
- Both Main and Alt+L: Ctrl+Alt+Up/Down selects the previous/next populated program in the current bank. Alt+Shift+Up/Down selects the previous/next populated bank, retaining the current program number if mapped or selecting the first populated program otherwise. Boundaries are silent and focus stays put. In Alt+L, Tab and Shift+Tab traverse parameter grid, value, Bank, Program, Edit Shortcuts and Close. The title and entry announcement include channel, bank, program and instrument name. The main view also places Bank and Program directly before Edit Shortcuts.
- Both views: Ctrl+Shift+Up/Down adjusts the current channel output gain (Alt+U, dB), and Ctrl+Left/Right sends MIDI pan CC10 (0–127, centre 64 unless the SFZ defines another default). The existing Step multiplies 0.1 dB or one CC unit. The selected MIDI channel, not the focused fader, is the target. SFZ response to CC10 depends on the instrument's MIDI implementation.
- Mute and solo preserve gains, persist with the plug-in state and presets, and allow several solo channels; mute takes priority. Silenced channels stop active voices and ignore new note-ons. Previously held notes need to be retriggered after unmuting; shared effect tails can decay naturally. Initialize clears both masks.
- All 14 quick commands can be reassigned in Edit Shortcuts. All 14 shortcuts share their assignments across Main and Alt+L, including the four program/bank shortcuts. Existing shortcut IDs and saved assignments are preserved. Alt+T remains independent. Legacy saved program defaults migrate automatically; conflicting custom assignments are resolved by disabling only the losing assignment. In Keyboard mode, M and S select their normal positions. Repeating any valid position announces the name and current value again. Shift+M/S control mute/solo in both themes. If a custom bare-letter command occupies a Keyboard position, Shift+letter remains a fallback when unassigned.
- Backspace resets labelled SFZ controllers to their reported initial values where available (standard MIDI fallback otherwise), SF2 CCs and generator offsets, and existing mixer parameters. It works in both Standard and Keyboard modes.

## TEST10 – Parameter context and extended reverb

- While the Alt+L parameter grid has focus, quick channel/bank/program changes announce channel, bank, program and instrument followed by the actual selected parameter and its value. Focus and matching parameter ID are preserved; if a parameter is unavailable, the announcement describes the actual fallback. For a program-dependent controller the announcement waits briefly for the audio thread to apply the new selection (if the host is not processing, it reports value pending rather than reading the previous instrument). Other controls and Main retain their usual announcements.
- Reverb level is now 0–1000%, default and Backspace 70%. The 0–100% gain calibration is unchanged. Above 100%, the SF2 wet return is amplified independently of dry and chorus, and SFZ uses the same linear wet scaling; the delay and panning-delay reverb modes also support the range. 1000% is ten times the 100% wet gain (+20 dB), not a 1000% dry/wet blend. This is a shared effect, not a per-program setting; it is saved in LSFX presets and host state. CC91 remains 0–127, GS/XG level messages remain 0–100% and can overwrite the manual setting when MIDI effects reception follows MIDI. High settings may overload the output, especially in unprocessed SF2 mode. Existing stored absolute values are retained; old normalized host automation for Reverb level may need remapping. SF2 exports do not embed this shared plugin effect.


## TEST11 – Four-band channel EQ and compressor efficiency

Alt+L appends EQ parameters after the existing rows, preserving previous Keyboard positions and VST3 parameter IDs. Each of the 16 MIDI channels has independent settings, regardless of bank/program selection. The EQ is available for SFZ and the standard multigroup SF2 engine (including imported GIG, Akai, Roland and Mirage); the optional single-stereo SF2 recovery build cannot provide independent SF2 channel processing.

| Band | Default type | Default frequency | Controls |
|---|---|---:|---|
| Low | Shelf (or Bell) | 100 Hz | Frequency, gain, Q, shelf slope, type |
| Low Mid | Bell | 500 Hz | Frequency, gain, Q |
| High Mid | Bell | 2500 Hz | Frequency, gain, Q |
| High | Shelf (or Bell) | 8000 Hz | Frequency, gain, Q, shelf slope, type |

Frequency: 20–20,000 Hz (DSP limits it below Nyquist at lower sample rates); gain: −24 to +24 dB, default 0; bell Q: 0.1–18, default 1. Shelf slope is the RBJ shape factor S, 0.1–1.0, default 1 (steepest monotonic shelf), not dB/octave. Q is used in Bell mode; shelf slope in Shelf mode. Both remain editable and retain their settings when switching type. EQ bypass defaults to Off (processing available); flat bands are skipped regardless. Backspace resets each selected field; Initialize resets all. Presets and REAPER state save the 17 fields per channel, old presets default to flat, and all fields can be automated. Existing shortcuts and contextual announcements remain unchanged.

EQ is inserted on each dry stereo group before its channel's compressor, preserving per-note SF2 and channel output routing. Groups sharing a channel share coefficients but have independent stereo filter memory. Native SF2 reverb/chorus sends are upstream of this dry channel mixer; shared returns are not equalized individually. The EQ is a mixer setting, not embedded in exported instrument sample/zone data. High boosts can overload outputs; use gain staging.

CPU: zero-gain bands and bypassed channels do not execute filter sample loops. Coefficients are cached and calculated only when active settings change. Silent groups with no remaining filter history skip filter loops. Compressor Mix=0 avoids detector work and other compressor parameter reads. The compressor retains sample-by-sample RMS, attack, release, ratio and parallel mix, skips the logarithm below threshold, caches makeup gain and uses interpolated base-2 tables in the active detector/gain path. Fully silent blocks with an empty detector skip sample processing. No allocations or new locks occur in either DSP path. Standalone numerical tests compare the compressor to its original formula and exercise EQ at five sample rates. REAPER RT CPU and the full Windows/host validation remain to be measured; see TESTING.md.

## TEST12 – Keyboard, SFZ continuity and mixer CPU

- Shift+M and Shift+S are the default shared mute/solo shortcuts; M and S are ordinary Keyboard positions again. Existing saved bare M/S defaults migrate to Shift, with custom/disabled assignments preserved. Edit Shortcuts accepts free Shift+letter, modified printable keys and Ctrl/Alt navigation chords; actual overlapping assignments and native/OS-reserved gestures remain protected.
- Repeated valid Keyboard position keys announce the current parameter/value in Alt+L and the Instrument Editor F3/F4/F5. Empty positions and block boundaries remain silent.
- SFZ instrument-gain reads no longer acquire the engine audio lock. A bounded audio-thread FIFO recovers short MIDI channel messages after transient lock misses at the beginning of the next renderable block. Lost audio cannot be recovered; unsupported system messages or overflow retain the safety panic.
- When an additional SFZ slot is being loaded, keys that remain physically held are recovered on activation. Released keys, panic, mute, program changes and all-notes-off cancel deferred keys. These are late starts, not sample-accurate playback, and do not reconstruct sustain/release-trigger history from before the slot was ready. Existing voice limits and sample quality are unchanged.
- Reduced mixer work: cached fader conversion, vectorized stationary SFZ gains and summing, direct single-pair SF2 mixer path, route-send update only on changes/events, peak scans only when needed for sleep, division-free stereo delay wrap. No new audio parameter IDs or DSP quality reductions.
- Alt+S Status reports per-channel SFZ voice counts, deferred slot note-ons, recovered short MIDI events and dropped engine-swap blocks. These help distinguish voice stealing, source loading, and lock contention. Full REAPER RT CPU and SFZ streaming/voice behaviour still require a Windows session.

## TEST13 – LJuno channel low-pass filter (historical; superseded by TEST15)

Alt+L exposes Filter type (Native (original), LJuno low pass 12 dB/oct, LJuno low pass 24 dB/oct), LJuno filter cutoff (20–20000 Hz; default 18000 Hz, effective maximum 45% of sample rate), and LJuno filter resonance (0–100%, default 0). Each MIDI channel has independent settings, host automation, Backspace defaults and LSFX/host state persistence. The original filter cutoff/resonance offsets and SFZ region filters are unchanged. The new selector enables an optional stereo post-voice filter, not a replacement of individual sample-voice filters or their modulation. In the regular multigroup build it works on SF2 and converted instruments, including split note routes, and SFZ; the stereo recovery build exposes it only for SFZ. The chain is filter, EQ, compressor, output. Native SF2 shared reverb/chorus returns are not filtered.

The low-pass coefficients and Q mapping follow LJuno-116 0.99.69, with two identical sections in 24 dB mode. The cutoff is specified directly in Hz rather than the original synthesizer's normalized knob mapping. At high resonance the cascade can substantially amplify frequencies near cutoff; reduce the channel/input level if required. With Native LP selected and HP at zero, no new sample filtering occurs; active filters update coefficients only when settings change and skip silent blocks without residual state. No new allocations or locks in DSP. Existing grid positions after the added rows may shift; all parameter IDs are retained and new host parameters are appended.

## TEST14 – LJuno channel high-pass filter

Alt+L adds LJuno HP cutoff and LJuno HP resonance next to the low-pass controls. Both range from 0 to 100% in 1% steps, default 0. As in LJuno-116 0.99.69, cutoff zero bypasses the HP completely, even with resonance above zero; positive cutoff maps logarithmically from about 20 Hz to 6000 Hz (sample-rate limited). One resonant 12 dB/oct high-pass section uses Q = 0.5 + 7.5 × (resonance / 100)^2. HP is independent of Filter type: Native/12/24 LP can all be used with HP. The chain is native voice filters, optional LJuno LP, optional LJuno HP, channel EQ and compressor. Shared native SF2 reverb/chorus returns are excluded; the stereo recovery build exposes the extra filters only for SFZ.

All 16 channels have independent HP settings, including split SF2 note outputs. Backspace restores zero, host automation and LSFX/REAPER state are supported. Older states default to HP off; new automation parameters are appended after all TEST13 parameters. With HP off no HP sample processing or coefficient calculation occurs. Toggling HP resets only HP filter history and does not reset a running LP.

## TEST15 – Voice-level low-pass replacement

Native remains the untouched default. LJuno 12/24 dB/oct replace the native LP at the individual sample-voice stage in FluidSynth and sfizz; the TEST13/14 post-mix LP is no longer applied. Original filter-envelope depth, LFO, key/velocity tracking and existing MIDI filter modulators feed the replacement; the amplitude ADSR retains its existing role. In TEST15 cutoff 18000 Hz was neutral; TEST16 replaces the linear Hz knob with the original LJuno exponential control (see below). The resonance knob adds to the instrument's existing resonance, with Q limited to 12. CC74 brightness and CC71 resonance get a channel-local fallback only when not mapped to the native filter. CC64, note-off and voice lifecycle are unchanged. No filter sweep is invented when a patch has no filter envelope depth. For SFZ with several filters, the first filter drives the selected replacement and the original chain is skipped; region EQ is retained. The independent HP is still post-voice, zero bypass, then EQ and compression. SF2 native effect sends now receive the per-voice LP output.

All existing parameter IDs and stored numeric values remain unchanged, but TEST13/14 patches using the optional LP may sound different by design. The private dependency patches require a clean rebuild; Native performs no new sample filtering. Alternate modes have per-voice cost, proportional to polyphony, especially 24 dB. The dependency integration and real-time CPU require Windows CI and REAPER verification.

## TEST16 – Original LJuno LP cutoff scale

Alt+L: LJuno filter cutoff ranges from -1.00 to +1.00, step 0.01, default and Backspace +1.00, without a Hz suffix. The original LJuno base law is 40 × (min(18000, 0.45 × sample rate) / 40)^control, with a 20 Hz pre-modulation floor in 24 dB mode and final coefficient bounds 20 Hz to 45% of Nyquist (as in LJuno). This curve scales the original modulated cutoff of each sample voice relative to its +1.00 value. Unfiltered SFZ voices use the LJuno reference maximum as their base. Native mode and independent HP are unchanged. Existing saved Hz cutoff settings are approximately converted at load using the 18 kHz reference; the cutoff automation ID remains unchanged but older normalized automation requires remapping. The scale multiplier is recalculated only for changed controls, modes or sample rate.
