#pragma once
#include <array>
#include <atomic>
#include <juce_audio_utils/juce_audio_utils.h>
#include "Generator.h"

struct LayerInfo
{
    const char* id;        // parameter prefix
    const char* name;      // shown on the card
    int group;             // 0 = rhythm, 1 = melody branch
    int channelSolo;       // MIDI channel when the layer is dragged on its own
    int channelAll;        // MIDI channel inside the combined file
    const char* tagline;
};

inline const LayerInfo kLayers[gen::NumLayers] = {
    { "snare",   "SNARES",    0, 10, 10, "backbeat, ghosts, fills" },
    { "hat",     "HI-HATS",   0, 10, 10, "grooves and rolls" },
    { "open",    "OPEN HATS", 0, 10, 10, "off-beat splashes" },
    { "bass",    "808",       0, 1,  1,  "sub bass with glides" },
    { "lead",    "LEAD",      1, 1,  2,  "hooky, syncopated" },
    { "synth",   "SYNTH",     1, 1,  3,  "arpeggio patterns" },
    { "flute",   "FLUTE",     1, 1,  4,  "airy, legato phrases" },
    { "piano",   "PIANO",     1, 1,  5,  "melody + left hand" },
    { "pluck",   "PLUCK",     1, 1,  6,  "short staccato notes" },
    { "bells",   "BELLS",     1, 1,  7,  "sparse, ringing, echoes" },
    { "strings", "STRINGS",   1, 1,  8,  "sustained chords" },
    { "guitar",  "GUITAR",    1, 1,  9,  "strums and picking" },
};

// BeatForge makes no sound. Every layer is a random MIDI clip; you drag the clips onto FL Studio's channel rack.
class BeatForgeProcessor : public juce::AudioProcessor
{
public:
    BeatForgeProcessor();
    ~BeatForgeProcessor() override = default;

    void prepareToPlay (double, int) override {}
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    using juce::AudioProcessor::processBlock;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "BeatForge"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;

    // ---- random generation ----
    uint32_t seedOf (int layer) const { return seeds[(size_t) layer].load(); }
    void rollLayer (int layer);                 // new random clip for one layer
    void rollHarmony();                         // new random chord progression (shared by all layers)
    void rollAll();                             // new harmony + every layer that is not locked

    gen::Params paramsFor (int layer) const;
    gen::Clip clipFor (int layer) const;        // cached; regenerates when seed/key/scale/length/density change
    uint64_t clipSignature (int layer, bool includeDensity = true) const;   // changes whenever clipFor() would change
    juce::StringArray chordNames() const;       // the 4-chord progression, e.g. Fm Db Ab Eb
    int numBars() const;
    double tempo() const;

    bool layerOn (int layer) const   { return param ((juce::String (kLayers[layer].id) + "On").toRawUTF8()) > 0.5f; }
    bool layerLocked (int layer) const { return param ((juce::String (kLayers[layer].id) + "Lock").toRawUTF8()) > 0.5f; }
    float layerDensity (int layer) const { return param ((juce::String (kLayers[layer].id) + "Dens").toRawUTF8()); }

    // ---- files ----
    juce::File folder() const;
    juce::File fileForLayer (int layer) const;
    juce::File fileForAll() const;
    bool writeLayerFile (int layer, const juce::File& dest) const;    // one clip, ready for one instrument
    bool writeAllFile (const juce::File& dest) const;                 // every layer that is switched on, one track each

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    float param (const char* id) const { return apvts.getRawParameterValue (id)->load(); }
    static uint32_t randomSeed();
    void addTrack (juce::MidiFile& mf, int layer, const gen::Clip& clip, int channel) const;

    std::array<std::atomic<uint32_t>, gen::NumLayers> seeds;
    std::atomic<uint32_t> harmonySeed { 1 };                  // the progression you currently see in the header
    std::array<std::atomic<uint32_t>, gen::NumLayers> layerHarm;   // the progression each layer was generated with
    std::atomic<double> hostBpm { -1.0 };

    struct Cache { uint64_t sig = 0; bool valid = false; gen::Clip clip; };
    mutable juce::CriticalSection cacheLock;
    mutable std::array<Cache, gen::NumLayers> cache;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BeatForgeProcessor)
};
