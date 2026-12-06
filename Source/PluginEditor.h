#pragma once
#include <array>
#include "PluginProcessor.h"

// Dark theme with an orange accent.
class BeatForgeLookAndFeel : public juce::LookAndFeel_V4
{
public:
    BeatForgeLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool highlighted, bool down) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool highlighted, bool down) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool highlighted, bool down) override;

    static juce::Colour bg()     { return juce::Colour (0xff14161c); }
    static juce::Colour panel()  { return juce::Colour (0xff1d2027); }
    static juce::Colour accent() { return juce::Colour (0xffff7a1a); }
    static juce::Colour text()   { return juce::Colour (0xffe8eaf0); }
    static juce::Colour dim()    { return juce::Colour (0xff8a90a0); }
};

// Drag this onto an FL Studio channel or the playlist to drop the pattern in as MIDI.
// A plain click saves the file to Documents/BeatForge instead.
class MidiDragButton : public juce::Component, private juce::Timer
{
public:
    std::function<juce::File()> makeFile;

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    void timerCallback() override { label = "DRAG MIDI"; stopTimer(); repaint(); }

    juce::File pending;
    bool dragStarted = false;
    juce::String label { "DRAG MIDI" };
};

class BeatForgeEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit BeatForgeEditor (BeatForgeProcessor&);
    ~BeatForgeEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    using SliderAtt = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ComboAtt  = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using ButtonAtt = juce::AudioProcessorValueTreeState::ButtonAttachment;

    struct ComboBoxItem { juce::ComboBox box; juce::Label label; std::unique_ptr<ComboAtt> att; };
    struct KnobItem     { juce::Slider slider; juce::Label label; std::unique_ptr<SliderAtt> att; };
    struct ToggleItem   { juce::ToggleButton button; std::unique_ptr<ButtonAtt> att; };

    void addCombo  (ComboBoxItem&, const char* paramId, const char* title);
    void addKnob   (KnobItem&, const char* paramId, const char* title);
    void addToggle (ToggleItem&, const char* paramId, const char* title);
    void paintGrid (juce::Graphics&, juce::Rectangle<int> area);
    bool cellAt (juce::Point<int> p, int& row, int& col) const;
    int  gridSignature() const;
    void timerCallback() override;

    BeatForgeProcessor& proc;
    BeatForgeLookAndFeel laf;

    std::array<ComboBoxItem, 6> combos;   // style, 808 pattern, key, scale, chord rhythm, MIDI out
    std::array<KnobItem, 22>    knobs;
    std::array<ToggleItem, 5>   toggles;  // sequencer, chords, melody, free run, internal sound
    juce::TextButton randomizeButton { "RANDOMIZE" };
    juce::TextButton resetGridButton { "RESET GRID" };
    MidiDragButton   midiButton;

    juce::Rectangle<int> gridArea, hintArea;
    int lastStep = -2;
    int lastSignature = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BeatForgeEditor)
};
