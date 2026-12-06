#pragma once
#include <array>
#include <atomic>
#include <juce_audio_utils/juce_audio_utils.h>
#include "Engine.h"
#include "Voices.h"
#include "Effects.h"

class BeatForgeProcessor : public juce::AudioProcessor
{
public:
    BeatForgeProcessor();
    ~BeatForgeProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    using juce::AudioProcessor::processBlock;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "BeatForge"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 2.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;

    // ---- used by the editor ----
    std::atomic<int>  displayStep { -1 };
    std::atomic<bool> isRunning { false };

    bool isCustomActive() const { return customActive.load() != 0; }
    char getCell (int row, int col) const;          // drum rows 0-4 (kick, snare, clap, hat, open)
    void editCell (int row, int col);               // click a grid cell
    void resetCustom() { customActive.store (0); }
    bool writeMidiFile (const juce::File& dest, int bars);

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    struct Settings
    {
        EngineSettings eng;
        float swing = 0.0f;
        float kickLvl = 1, snareLvl = 0.9f, hatLvl = 0.7f, bassLvl = 0.9f, chordLvl = 0.7f, melLvl = 0.6f;
        float master = 0.75f, drive = 1.2f;
        float kickTune = 48.0f, kickDecay = 0.28f, bassDrive = 2.5f, tone = 0.55f;
        float pump = 0.4f, reverbMix = 0.2f, delayMix = 0.15f;
        double bpm = 140.0;
        bool seqOn = true, freeRun = false;
        int  midiOut = 1;          // 0 off, 1 all layers, 2 drums, 3 808, 4 chords, 5 melody
        bool soundOn = true;       // internal sound on/off
    };

    float param (const char* id) const { return apvts.getRawParameterValue (id)->load(); }
    Settings readSettings() const;
    void fireStep (int64_t globalStep, const Settings& s, const char* custom, int sampleInBlock);
    void emitNote (int channel, int note, float vel, double lengthSamples, int sampleInBlock);
    void flushPending (int sampleInBlock);
    void handleMidi (const juce::MidiMessage& m);

    BeatVoices voices;
    SynthBank chords, lead;
    StereoDelay delay;
    Ducker ducker;
    juce::Reverb reverb;

    static constexpr int kChunk = 1024;
    float dryL[kChunk] = {}, dryR[kChunk] = {}, revL[kChunk] = {}, revR[kChunk] = {}, revGain[kChunk] = {};

    enum { S_KICK, S_SNARE, S_HAT, S_BASS, S_CHORD, S_LEAD, S_MASTER, S_DRIVE, S_REVERB, S_DELAY, S_PUMP, S_COUNT };
    juce::SmoothedValue<float> sm[S_COUNT];

    double sampleRate = 44100.0;
    double stepSeconds = 60.0 / 140.0 / 4.0;
    double freePos = 0.0;          // free-run position, in 16th-note steps
    double expectedPos = 0.0;      // where the host should be at the next block start
    int64_t nextStep = 0;
    bool wasRunning = false;
    int lastStyle = -1;
    std::atomic<double> lastHostBpm { 140.0 };

    // ---- MIDI output ----
    juce::MidiBuffer midiOut;
    struct PendingOff { int64_t at; int ch; int note; };
    PendingOff pend[256];
    int nPend = 0;
    int64_t sampleClock = 0;
    int64_t nextDue = INT64_MAX;
    float soundGain = 1.0f;

    // user-edited drum grid (5 rows x 16 steps)
    std::atomic<int> customActive { 0 };
    std::array<std::atomic<char>, 80> customPat;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BeatForgeProcessor)
};
