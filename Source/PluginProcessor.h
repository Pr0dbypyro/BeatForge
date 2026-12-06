#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "Patterns.h"
#include "Voices.h"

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
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 1.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;

    // Read by the editor to draw the playhead.
    std::atomic<int>  displayStep { -1 };
    std::atomic<bool> isRunning { false };

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    struct Settings
    {
        int style = 0, bassPattern = 0, key = 5, scale = 0, chordRhythm = 0, chordOct = 0, melOct = 0;
        bool chordsOn = true, melodyOn = true;
        float chordLvl = 0.8f, melLvl = 0.8f, melDensity = 0.5f;
        uint32_t seed = 1;
        float swing = 0.0f, humanize = 0.5f;
        float kickLvl = 1.0f, snareLvl = 1.0f, hatLvl = 1.0f, bassLvl = 1.0f, master = 0.8f;
        double bpm = 140.0;
        bool seqOn = true, freeRun = false;
    };

    float param (const char* id) const { return apvts.getRawParameterValue (id)->load(); }
    Settings readSettings() const;
    void triggerStep (int64_t globalStep, const Settings& s);
    void handleMidi (const juce::MidiMessage& m, const Settings& s);

    BeatVoices voices;
    SynthBank chords, lead;
    double sampleRate = 44100.0;
    double freePos = 0.0;          // free-run position, in 16th-note steps
    double expectedPos = 0.0;      // where the host should be at the next block start
    int64_t nextStep = 0;
    bool wasRunning = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BeatForgeProcessor)
};
