#pragma once
#include <array>
#include <functional>
#include <memory>
#include "PluginProcessor.h"

using StatusFn = std::function<void (const juce::String&)>;

// ---------------------------------------------------------------- look
class NeonLookAndFeel : public juce::LookAndFeel_V4
{
public:
    NeonLookAndFeel();
    void drawComboBox (juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    juce::Font getPopupMenuFont() override;
    void drawPopupMenuBackground (juce::Graphics&, int w, int h) override;
};

namespace look
{
    juce::Colour layerColour (int layer);
    void glow (juce::Graphics&, juce::Rectangle<float> r, float corner, juce::Colour c, float strength);
    void drawDice (juce::Graphics&, juce::Rectangle<float> r, juce::Colour c, int face, float angle, bool filled);
    void drawIcon (juce::Graphics&, int layer, juce::Rectangle<float> r, juce::Colour c);
    juce::Font font (float size, bool bold, float tracking = 0.0f);
}

// Starts an external drag of a MIDI file (used by cards and the DRAG ALL button).
struct FileDragger
{
    juce::File pending;
    bool started = false;
    void down (const juce::File& f) { pending = f; started = false; }
    bool drag (const juce::MouseEvent& e, juce::Component* source, const StatusFn& status);
    bool up (const StatusFn& status);                 // true if it was a plain click (file saved)
};

// ---------------------------------------------------------------- one generated MIDI clip
class LayerCard : public juce::Component, private juce::Timer
{
public:
    LayerCard (BeatForgeProcessor&, int layer, StatusFn status);
    ~LayerCard() override = default;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;

    void sync();                                      // pick up new seed / settings and animate
    void setRollDelay (float seconds) { pendingDelay = seconds; }

private:
    enum Hot { None, ClipArea, Dice, Lock, On, Dens };
    Hot regionAt (juce::Point<float> p) const;
    void setBoolParam (const juce::String& id, bool v);
    void setDensityFrom (float x);
    void timerCallback() override;
    void paintClip (juce::Graphics&, juce::Rectangle<float> r);
    void startRoll (float delay);

    BeatForgeProcessor& proc;
    const int layer;
    const juce::Colour col;
    StatusFn status;

    gen::Clip clip;
    uint32_t lastSeed = 0;
    uint64_t lastSig = 0;
    int bars = 4;

    juce::Rectangle<float> clipR, diceR, lockR, onR, densR;
    Hot hot = None;
    float hoverA = 0.0f, rollT = 1.0f, rollDelay = 0.0f, pendingDelay = 0.0f;
    int dieFace = 5;
    bool draggingDensity = false;
    FileDragger dragger;
    uint64_t lastSigNoDensity = 0;
    Hot downHot = None;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LayerCard)
};

// ---------------------------------------------------------------- header widgets
class GlowButton : public juce::Component, private juce::Timer
{
public:
    explicit GlowButton (juce::String t) : text (std::move (t)) { startTimerHz (30); }
    std::function<void()> onClick;
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override { ripple = 0.001f; if (onClick) onClick(); }
    void mouseEnter (const juce::MouseEvent&) override { hover = true; }
    void mouseExit (const juce::MouseEvent&) override { hover = false; }
private:
    void timerCallback() override { phase += 0.035f; if (ripple > 0) { ripple += 0.07f; if (ripple > 1) ripple = 0; } repaint(); }
    juce::String text; bool hover = false; float phase = 0, ripple = 0;
};

class IconButton : public juce::Component
{
public:
    std::function<void()> onClick;
    juce::Colour colour { 0xffb074ff };
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override { spin = 1.0f; startSpin(); if (onClick) onClick(); }
    void mouseEnter (const juce::MouseEvent&) override { hover = true; repaint(); }
    void mouseExit (const juce::MouseEvent&) override { hover = false; repaint(); }
private:
    struct Spinner : juce::Timer { IconButton& o; explicit Spinner (IconButton& b) : o (b) {} void timerCallback() override { o.spin -= 0.05f; if (o.spin <= 0) { o.spin = 0; stopTimer(); } o.repaint(); } };
    void startSpin() { if (! spinner) spinner = std::make_unique<Spinner> (*this); spinner->startTimerHz (30); }
    bool hover = false; float spin = 0; std::unique_ptr<Spinner> spinner;
};

class DragAllButton : public juce::Component
{
public:
    std::function<juce::File()> makeFile;
    StatusFn status;
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override { dragger.down (makeFile ? makeFile() : juce::File()); }
    void mouseDrag (const juce::MouseEvent& e) override { dragger.drag (e, this, status); }
    void mouseUp (const juce::MouseEvent&) override { if (dragger.up (status)) { flash = 1.0f; repaint(); } }
    void mouseEnter (const juce::MouseEvent&) override { hover = true; repaint(); }
    void mouseExit (const juce::MouseEvent&) override { hover = false; repaint(); }
private:
    FileDragger dragger; bool hover = false; float flash = 0;
};

// click-and-drag number box (tempo)
class ValueBox : public juce::Component
{
public:
    explicit ValueBox (juce::RangedAudioParameter* p) : param (p) {}
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override { startValue = param->convertFrom0to1 (param->getValue()); if (param) param->beginChangeGesture(); }
    void mouseDrag (const juce::MouseEvent& e) override { set (startValue + (float) (e.getDistanceFromDragStartX() - e.getDistanceFromDragStartY()) * 0.5f); }
    void mouseUp (const juce::MouseEvent&) override { if (param) param->endChangeGesture(); }
    void mouseDoubleClick (const juce::MouseEvent&) override { set (140.0f); }
private:
    void set (float v) { param->setValueNotifyingHost (param->convertTo0to1 (juce::jlimit (60.0f, 200.0f, std::round (v)))); repaint(); }
    juce::RangedAudioParameter* param; float startValue = 140.0f;
};

// ---------------------------------------------------------------- the editor
class BeatForgeEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit BeatForgeEditor (BeatForgeProcessor&);
    ~BeatForgeEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    using ComboAtt = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    struct ComboItem { juce::ComboBox box; std::unique_ptr<ComboAtt> att; };

    void timerCallback() override;
    void setStatus (const juce::String&);
    void generateAll();
    void buildBackground();
    void paintHeader (juce::Graphics&);

    BeatForgeProcessor& proc;
    NeonLookAndFeel laf;

    std::array<ComboItem, 3> combos;                         // key, scale, length
    std::unique_ptr<ValueBox> tempoBox;
    GlowButton generateButton { "GENERATE ALL" };
    DragAllButton dragAll;
    IconButton harmonyDice;
    std::array<std::unique_ptr<LayerCard>, gen::NumLayers> cards;

    juce::Image background;
    juce::Path titlePath;
    juce::Rectangle<int> titleArea, footerArea, chipsArea, rhythmLabel, melodyLabel;
    juce::StringArray chords;
    juce::String status { "Drag any clip onto FL Studio's channel rack. Re-roll as often as you like." };
    float phase = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BeatForgeEditor)
};
