# BeatForge v3 (VST3 for FL Studio)

A beat machine and MIDI generator. It plays its own synthesized drums, gliding 808, chord pad and
lead, and it can also send everything it generates as live MIDI to your other instruments.
Plays in sync with FL Studio's transport and also responds to MIDI notes.

## What's new in v3: MIDI generator mode
- **MIDI OUT** selector: Off, All layers, Drums only, 808 only, Chords only, Melody only.
  - All layers: drums on channel 10 (standard drum notes: 36 kick, 38 snare, 39 clap, 42 hat, 46 open hat),
    808 on channel 1, chords on channel 2, melody on channel 3.
  - A single layer is sent on channel 10 (drums) or channel 1 (everything else).
- **SOUND** switch: turn the internal sound off to hear only the instruments you route the MIDI to.
- Notes are sent sample-accurately, every note gets its note-off, and everything is released the moment
  you stop the transport. Incoming MIDI still plays the internal sound; with MIDI OUT = Off it is passed through untouched.

### Using it as a MIDI generator in FL Studio (not yet verified in FL: read this)
FL's manual documents the receiving side: any instrument has an **Input port** in its wrapper
Settings tab, and plugins with matching port numbers are linked. What I could not confirm is whether
FL routes MIDI coming OUT of a VST3 plugin. Try this:
1. Add BeatForge as a generator. Open its wrapper settings (the gear/arrow icon at the top of the plugin
   window), go to the **Settings** tab and set the **Output port** to 1, if your version shows that control.
2. Add the instrument you want to play (FPC, Sytrus, Serum...). In its wrapper Settings tab set **Input port** to 1.
3. Switch BeatForge's SOUND off, press play. The target instrument should now play the generated notes.
4. For separate instruments per layer, add four BeatForge instances set to Drums / 808 / Chords / Melody
   on ports 1-4, each feeding its own instrument.

If there is no Output port control, or no notes arrive, use **DRAG MIDI** (or click it to save a .mid into
Documents/BeatForge). That gives you real piano-roll notes on separate tracks with no routing at all.

## What was new in v2
**Sound**
- Rebuilt drums: pitch-swept kick with click and saturation (tune and decay knobs),
  two-tone snare, filtered-noise clap, metallic 808-style hats, open hat that chokes properly.
- 808 with soft attack, saturation (808 Drive) and real glide on slide notes (Drill uses them).
- Stereo chord pad and lead with a tone filter, detune width and lead vibrato.
- Effects: reverb, tempo-synced ping-pong delay (dotted eighth), sidechain pump on the kick,
  master drive. All knobs are smoothed, so turning them never clicks.

**Workflow**
- Click the drum grid to edit the pattern (hats cycle hit / soft / off). RESET GRID restores the style.
- RANDOMIZE picks a new seed.
- DRAG MIDI: drag the button onto an FL channel or the playlist to get the drums, 808, chords
  and melody as separate MIDI tracks (drums on channel 10 with standard drum notes).
  A plain click saves the .mid into Documents/BeatForge instead.
- Edited grids are saved with your FL project.
- Same-seed repeatability and sample-accurate timing, identical at any host buffer size.

## Status (read this first)
Tested headlessly on Linux with a simulated host (JUCE 8.0.6): MIDI output (164 of 164 notes on their exact
sample, matching note-offs, channel mapping, solo layers, no stuck notes on stop), audio sanity across all six styles,
kick timing to within 1 sample, reverb / delay / pump behaviour, buffer-size independence,
grid editing, project save/load, MIDI export validity (checked with an independent MIDI library),
and a spectrum check of every instrument. It has NOT been loaded inside FL Studio, and I have not
heard it. The Windows build comes from the GitHub recipe below.

## Updating an existing GitHub repo
1. Close FL Studio first (it locks the old plugin file).
2. In your repo, upload the new files over the old ones (drag the contents of this folder
   into the page that opens from "Add file > Upload files"). Same names replace the old ones.
   You do not need to re-upload the hidden `.github` folder.
3. Open the Actions tab; the build starts by itself. When the tick is green, download
   `BeatForge-windows-latest`, take `BeatForge.vst3`, and replace the old file in
   `C:\Program Files\Common Files\VST3\`.
4. Reopen FL Studio. If it doesn't show the new interface, Options > Manage plugins >
   Find installed plugins.

## Build yourself
Windows: install Visual Studio 2022 Build Tools (C++ workload), CMake and Git, then
    cmake -S . -B build -G "Visual Studio 17 2022"
    cmake --build build --config Release --target BeatForge_VST3
macOS: `cmake -S . -B build -G Xcode` then the same build line.

## Using it in FL Studio
Add BeatForge as a generator in the Channel rack and press play. It follows FL's tempo.
FREE RUN plays without the transport. SEQUENCER off = play it from MIDI only.
MIDI notes: 36 kick, 38 snare, 39 clap, 42 closed hat, 46 open hat, anything else = 808 at that pitch.

## Controls
Selectors: Style, 808 Pattern, Key, Scale, Chord Rhythm, MIDI Out.
Buttons: Sequencer, Chords, Melody, Free Run, Sound, Randomize, Reset Grid, Drag MIDI.
Row 1 levels: Kick, Snare/Clap, Hats, 808, Chords, Melody, Master, Drive.
Row 2 sound: Kick Tune, Kick Decay, 808 Drive, Pad Tone, Pump, Reverb, Delay, Swing (-1 = style default).
Row 3 feel: Seed, Humanize, Melody Density, Chord Octave, Melody Octave, Free-Run BPM.

## Project layout
    CMakeLists.txt
    .github/workflows/build.yml   cloud build for Windows and macOS
    Source/Patterns.h             style patterns, scales, melody generator
    Source/Engine.h               decides which notes play on each step (audio, grid and MIDI all use it)
    Source/Dsp.h, Voices.h        filters, drum / 808 / pad / lead synthesis
    Source/Effects.h              delay and sidechain pump
    Source/PluginProcessor.*      sequencer, transport sync, effects chain, MIDI export, state
    Source/PluginEditor.*         the interface
