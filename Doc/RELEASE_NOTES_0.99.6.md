# LSFX 0.99.6 — 2 December 2026

A major update to the accessible multitimbral sampler and universal instrument editor, combining broader library import with an independent sound-design character, while retaining native SF2/SFZ playback and conversion.

## Sample-library import

- Experimental GIG 1/2 PCM16/24 and losslessly compressed EWAV16 import, with key/velocity zones, stereo, tuning and supported loops.
- Experimental Akai S900/S950 (12-bit), S1000/S3000 (16-bit) raw floppy images and supported TD0 images.
- Experimental Roland S-50/S-550 (12-bit), Roland S-770 SYS-772 v2 first-floppy images (complete patches only), and Ensoniq Mirage (8-bit) raw floppy images.
- Imports preserve supported samples and mapping; hardware synthesis, unsupported dimensions and envelopes may be approximated. Direct physical floppy acquisition, S-770 multi-disk assembly and unsupported image encodings are not included.

## Sound design and mixing

- Native / LJuno 12 dB/oct / LJuno 24 dB/oct low-pass selection per MIDI channel. LJuno replaces the native LP per voice, retaining existing filter envelopes, LFO and MIDI modulation, including CC74/71. Native remains the default. Original exponential cutoff scale (-1.00 to +1.00); +1.00 is neutral as a multiplier relative to the original modulated cutoff.
- Independent resonant 12 dB/oct channel high-pass; zero cutoff is true bypass.
- Four-band EQ on each of 16 MIDI channels, with independent Shelf/Bell selection on Low and High bands, frequency, gain, Q and shelf shape. Flat bands skip filtering. EQ precedes the parallel compressor.
- Shared reverb level extended to 1000% (up to +20 dB wet gain relative to 100%); MIDI send and incoming MIDI effect-level ranges remain unchanged. High levels may overload outputs.
- Compressor, mixer, delay and silent-processing optimizations; SFZ continuity improvements, deferred MIDI recovery and additional status diagnostics. Actual RT CPU depends on the instruments, active voices and effects.

## Accessibility and workflow

- 80 customizable contextual assignments, including 14 shared quick shortcuts in Main and Alt+L. Ctrl+Up/Down changes MIDI channel; Ctrl+Alt+Up/Down changes program; Alt+Shift+Up/Down changes bank; Ctrl+Shift+Up/Down changes channel gain; Ctrl+Left/Right changes MIDI pan; Shift+M/S toggles mute/solo; +/- adjusts master output.
- Focus remains on the current control. Alt+L announces the selected instrument and, in the grid, the current parameter/value after channel, bank or program changes. Bank and Program are reachable by Tab.
- Keyboard direct positions repeat their announcement when pressed again; Shift+letter assignments are accepted when free. Improved Backspace reset and import focus.
- Updated About, README and both HTML guides.

## Compatibility

- 16 MIDI channels, 64 stereo outputs, existing plug-in IDs and editable SF2/SFZ project formats retained. No DSP or import changes relative to TEST16.
- LSFX mixer/effects and replacement filter algorithms are live settings, not embedded in standard SF2/SFZ exports. Save the LSFX preset or REAPER state to retain them. Original sample licenses still apply.
- Older normalized automation for Reverb level or the experimental LJuno cutoff range may need remapping. Old saved cutoff values in Hz are approximately migrated.
- The user confirmed the TEST16 filter response during playback; build and host verification of this release package are still required.

Windows x64 VST3: `LSFX.0.99.6.Windows.x64.VST3.zip`.
