# BeatForge (VST3 for FL Studio)

A self-contained beat machine. It synthesizes its own drums, 808, chord pad and
lead in real time (no samples), plays in sync with FL Studio's transport, and also
responds to MIDI notes. It has its own interface: a live 16-step grid with a moving
playhead, plus selectors, knobs and toggles for everything.

**Styles:** Trap, Boom Bap, House, Drill, Lo-Fi, Dubstep
**Bass patterns:** Style default, Sustained root, Octave bounce, Offbeat, Random
**Harmony:** 5 scales (Minor, Major, Dorian, Phrygian, Harmonic Minor), a chord pad
(Sustained / Stabs / Arpeggio) and a generated melody that lands on chord tones

## Status (read this first)
- Compiles cleanly as a VST3 with JUCE 8.0.6 (tested on Linux).
- Tested headlessly against a simulated host transport: the kick track matched an
  independent reference at 0.99 correlation with 0 samples of lag, and the rendered
  chords land on the correct pitches (checked by spectrum analysis).
- The interface was rendered offscreen to check the layout; it has not been
  clicked through in a real host.
- It has NOT been loaded inside FL Studio itself. The binary is unsigned.
  If something misbehaves in FL, tell me what you see.

## Build on Windows
1. Install **Visual Studio 2022 Build Tools** (workload: "Desktop development with C++"),
   **CMake** and **Git**.
2. In this folder, open a terminal and run:

       cmake -S . -B build -G "Visual Studio 17 2022"
       cmake --build build --config Release --target BeatForge_VST3

   (The first configure downloads JUCE automatically; it takes a few minutes.)
3. Copy `build\BeatForge_artefacts\Release\VST3\BeatForge.vst3` into
   `C:\Program Files\Common Files\VST3\` (needs admin rights).

## Build on macOS
       cmake -S . -B build -G Xcode
       cmake --build build --config Release --target BeatForge_VST3
Then copy the `.vst3` to `~/Library/Audio/Plug-Ins/VST3/`.

## Use in FL Studio
1. Options > Manage plugins > **Find installed plugins** (or "Verify plugins").
2. In the Channel Rack click **+** and pick **BeatForge**.
3. Press play. It follows FL's transport and tempo. Enable **Free Run** to play
   without the transport (uses the "Free-Run BPM" knob).
4. Turn **Sequencer On** off if you only want to play it from MIDI.

## Parameters
Style, 808 Pattern, Key, Scale, Chord Rhythm, Seed (same seed = same beat),
Swing (-1 = style default), Humanize, Melody Density, Chord / Melody octave,
levels for Kick, Snare+Clap, Hats, 808, Chords, Melody and Master,
Sequencer / Chords / Melody on-off, Free Run, Free-Run BPM.

## MIDI notes
36 kick, 38 snare, 39 clap, 42 closed hat, 46 open hat, any other note = 808 at that pitch.

## Project layout
    CMakeLists.txt
    Source/Patterns.h        pattern data and the deterministic randomness
    Source/Voices.h          drum / 808 synthesis and the chord + lead synth
    Source/PluginProcessor.* sequencer, transport sync, MIDI, parameters
    Source/PluginEditor.*    the interface

## Easiest way to get the plugin file (no Visual Studio needed)
This repo includes a GitHub Actions recipe (`.github/workflows/build.yml`) that builds
the VST3 for Windows and macOS in the cloud.
1. Create a free GitHub account and a new repository.
2. Upload the contents of this folder, including the hidden `.github` folder.
3. Open the repo's **Actions** tab, choose **Build BeatForge**, click **Run workflow**.
4. When it finishes (about 10 minutes), open the run and download the
   **BeatForge-windows-latest** artifact (a zip).
5. Unzip it and copy `BeatForge.vst3` into `C:\Program Files\Common Files\VST3\`.
   On Windows, JUCE makes the VST3 as a folder named `BeatForge.vst3`; copy the whole folder.
The workflow itself has not been run yet, so if a step fails, send me the error text.
