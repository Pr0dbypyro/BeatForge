# BeatForge v5 - random MIDI generator for FL Studio

BeatForge makes no sound. It generates **random MIDI**, a different result every time you roll, for:

- **Rhythm:** SNARES, HI-HATS, OPEN HATS, 808
- **Melody branches:** LEAD, SYNTH, FLUTE, PIANO, PLUCK, BELLS, STRINGS, GUITAR

Every one of these is its own clip. Drag any clip onto FL Studio's channel rack.

## How to use it
1. Add BeatForge to the channel rack (it is silent). Choose a Key, Scale and Length.
2. Press **GENERATE ALL**, or the dice on a single card, to roll new random MIDI. Each card shows its clip.
3. **Drag a clip** (the dark panel in a card) onto the channel rack or playlist. A plain click saves it as a
   .mid in `Documents\BeatForge` instead, if dragging out of the window ever fails.
4. **DRAG ALL** drops one MIDI file with a track per layer that is switched on.
5. Per card: the **power** button includes/excludes the layer from DRAG ALL, the **lock** keeps its exact notes
   through GENERATE ALL (even when the chords change), and **DENSITY** sets how busy it is.
6. The **harmony** (4 chords, shown top right) is shared by the 808 and every melody branch so they fit together.
   Its dice re-harmonises every unlocked layer. The fallback tempo is only used if FL does not report one.

## What each layer generates
- **Snares:** a backbeat (half-time, standard or off-kilter) with ghost notes, plus rolls and fills at phrase ends.
- **Hi-hats:** 8th or 16th grooves with accents, loop variations and 1/32 or triplet rolls.
- **Open hats:** a few off-beat splashes per bar.
- **808:** notes that follow the chord roots, staccato or sustained, with glides (overlapping notes).
- **Lead:** a hooky syncopated motif that repeats and varies over 4-bar phrases and resolves to the chord root.
- **Synth:** chord arpeggios (up, down, ping-pong, skip, random).
- **Flute:** legato notes in a high register with grace notes and breaths.
- **Piano:** a melody on top with a left hand (root + fifth, broken chord, or block chords).
- **Pluck:** short staccato phrases. **Bells:** sparse, high, long notes with optional echoes.
- **Strings:** sustained chords with smooth voice leading. **Guitar:** strummed or fingerpicked chords.

Drums use standard notes (38 snare, 42 closed hat, 46 open hat) on channel 10. The combined file puts the 808
on channel 1 and each melody branch on its own channel (2 to 9).

## Status (read this first)
Tested headlessly on Linux with a simulated host (JUCE 8.0.6):
- the generator: 90,720 clips / over 4 million notes across every layer, key, scale, length and density, all
  in key, in the instrument's range and with no overlapping notes; deterministic per seed; 200 distinct clips
  from 200 seeds for every layer; each instrument measurably behaves differently (flute holds longest, pluck is
  shortest, bells sit highest, strings sustain a bar); the 808 lands on the chord root about 3 in 4 times.
  The tests found and fixed real bugs (808 out of key on diminished chords, strings voiced out of key).
- the plugin: silent, follows host tempo, files match the clips exactly, locks hold, state reloads identically.
- the interface: simulated clicks on dice, lock, power, density and clip, plus screenshots.

NOT tested: loading it in FL Studio, and the actual drag-and-drop into the channel rack (needs a real window
and FL). The musical quality is measured, but I could not listen to it, so how it *sounds* is for you to judge.

## Build / update
Upload these files to your GitHub repo (Add file > Upload files); the Actions tab builds
`BeatForge-windows-latest`. Replace `BeatForge.vst3` in `C:\Program Files\Common Files\VST3\` (close FL first),
then in FL: Options > Manage plugins > Find installed plugins.
Local build: `cmake -S . -B build -G "Visual Studio 17 2022"` then
`cmake --build build --config Release --target BeatForge_VST3`.

## Project layout
    CMakeLists.txt
    .github/workflows/build.yml   cloud build for Windows and macOS
    Source/Generator.h            the random generators (pure C++, no JUCE)
    Source/PluginProcessor.*      parameters, seeds / rolling / locking, MIDI file writer, project state
    Source/PluginEditor.*         the interface
