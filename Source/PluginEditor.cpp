#include "PluginEditor.h"

//==============================================================================
BeatForgeLookAndFeel::BeatForgeLookAndFeel()
{
    using C = juce::Colour;
    setColour (juce::ResizableWindow::backgroundColourId, bg());
    setColour (juce::Label::textColourId, dim());
    setColour (juce::Slider::textBoxTextColourId, text());
    setColour (juce::Slider::textBoxOutlineColourId, C (0x00000000));
    setColour (juce::Slider::textBoxBackgroundColourId, C (0x00000000));
    setColour (juce::ComboBox::backgroundColourId, panel());
    setColour (juce::ComboBox::textColourId, text());
    setColour (juce::ComboBox::outlineColourId, C (0xff2c303a));
    setColour (juce::ComboBox::arrowColourId, accent());
    setColour (juce::PopupMenu::backgroundColourId, panel());
    setColour (juce::PopupMenu::textColourId, text());
    setColour (juce::PopupMenu::highlightedBackgroundColourId, accent());
    setColour (juce::PopupMenu::highlightedTextColourId, bg());
}

void BeatForgeLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                             float startAngle, float endAngle, juce::Slider&)
{
    auto bounds = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (4.0f);
    const float radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) / 2.0f;
    const auto centre = bounds.getCentre();
    const float angle = startAngle + pos * (endAngle - startAngle);
    const float arcR = radius - 2.0f;

    g.setColour (panel());
    g.fillEllipse (centre.x - radius, centre.y - radius, radius * 2.0f, radius * 2.0f);

    juce::Path track;
    track.addCentredArc (centre.x, centre.y, arcR, arcR, 0.0f, startAngle, endAngle, true);
    g.setColour (juce::Colour (0xff2c303a));
    g.strokePath (track, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    juce::Path value;
    value.addCentredArc (centre.x, centre.y, arcR, arcR, 0.0f, startAngle, angle, true);
    g.setColour (accent());
    g.strokePath (value, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    juce::Path tick;
    tick.addRoundedRectangle (-1.5f, -radius + 5.0f, 3.0f, radius * 0.42f, 1.5f);
    g.setColour (text());
    g.fillPath (tick, juce::AffineTransform::rotation (angle).translated (centre.x, centre.y));
}

void BeatForgeLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool, bool)
{
    auto r = b.getLocalBounds().toFloat().reduced (1.0f);
    const bool on = b.getToggleState();
    g.setColour (on ? accent() : panel());
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (on ? juce::Colour (0xffffa05a) : juce::Colour (0xff2c303a));
    g.drawRoundedRectangle (r, 6.0f, 1.0f);
    g.setColour (on ? bg() : dim());
    g.setFont (juce::Font (juce::FontOptions (12.0f, juce::Font::bold)));
    g.drawText (b.getButtonText(), b.getLocalBounds(), juce::Justification::centred);
}

void BeatForgeLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&,
                                                 bool highlighted, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (down ? accent() : highlighted ? juce::Colour (0xff2c303a) : panel());
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (accent());
    g.drawRoundedRectangle (r, 6.0f, 1.2f);
}

void BeatForgeLookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool down)
{
    g.setColour (down ? bg() : accent());
    g.setFont (juce::Font (juce::FontOptions (12.0f, juce::Font::bold)));
    g.drawText (b.getButtonText(), b.getLocalBounds(), juce::Justification::centred);
}

//==============================================================================
void MidiDragButton::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (BeatForgeLookAndFeel::panel());
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (BeatForgeLookAndFeel::accent());
    g.drawRoundedRectangle (r, 6.0f, 1.2f);
    g.setFont (juce::Font (juce::FontOptions (12.0f, juce::Font::bold)));
    g.drawText (label, getLocalBounds(), juce::Justification::centred);
}

void MidiDragButton::mouseDown (const juce::MouseEvent&)
{
    dragStarted = false;
    pending = makeFile ? makeFile() : juce::File();
}

void MidiDragButton::mouseDrag (const juce::MouseEvent& e)
{
    if (! dragStarted && e.getDistanceFromDragStart() > 6 && pending.existsAsFile())
    {
        dragStarted = true;
        juce::DragAndDropContainer::performExternalDragDropOfFiles ({ pending.getFullPathName() }, false, this, nullptr);
    }
}

void MidiDragButton::mouseUp (const juce::MouseEvent&)
{
    if (dragStarted || ! pending.existsAsFile()) return;

    auto dir = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("BeatForge");
    dir.createDirectory();
    const bool ok = pending.copyFileTo (dir.getChildFile (pending.getFileName()));
    label = ok ? "SAVED" : "FAILED";
    repaint();
    startTimer (2200);
}

//==============================================================================
void BeatForgeEditor::addCombo (ComboBoxItem& c, const char* id, const char* title)
{
    if (auto* p = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (id)))
        c.box.addItemList (p->choices, 1);
    c.att = std::make_unique<ComboAtt> (proc.apvts, id, c.box);
    c.label.setText (title, juce::dontSendNotification);
    c.label.setJustificationType (juce::Justification::centredLeft);
    c.label.setFont (juce::Font (juce::FontOptions (11.0f)));
    addAndMakeVisible (c.box);
    addAndMakeVisible (c.label);
}

void BeatForgeEditor::addKnob (KnobItem& k, const char* id, const char* title)
{
    k.slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    k.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 16);
    k.att = std::make_unique<SliderAtt> (proc.apvts, id, k.slider);
    k.label.setText (title, juce::dontSendNotification);
    k.label.setJustificationType (juce::Justification::centred);
    k.label.setFont (juce::Font (juce::FontOptions (11.0f)));
    addAndMakeVisible (k.slider);
    addAndMakeVisible (k.label);
}

void BeatForgeEditor::addToggle (ToggleItem& t, const char* id, const char* title)
{
    t.button.setButtonText (title);
    t.att = std::make_unique<ButtonAtt> (proc.apvts, id, t.button);
    addAndMakeVisible (t.button);
}

BeatForgeEditor::BeatForgeEditor (BeatForgeProcessor& p)
    : AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&laf);

    addCombo (combos[0], "style",    "STYLE");
    addCombo (combos[1], "bassPat",  "808 PATTERN");
    addCombo (combos[2], "key",      "KEY");
    addCombo (combos[3], "scale",    "SCALE");
    addCombo (combos[4], "chordRhy", "CHORD RHYTHM");
    addCombo (combos[5], "midiOut",  "MIDI OUT");

    // row 1: levels
    addKnob (knobs[0],  "kickLvl",  "KICK");
    addKnob (knobs[1],  "snareLvl", "SNARE/CLAP");
    addKnob (knobs[2],  "hatLvl",   "HATS");
    addKnob (knobs[3],  "bassLvl",  "808");
    addKnob (knobs[4],  "chordLvl", "CHORDS");
    addKnob (knobs[5],  "melLvl",   "MELODY");
    addKnob (knobs[6],  "master",   "MASTER");
    addKnob (knobs[7],  "drive",    "DRIVE");
    // row 2: sound shaping and space
    addKnob (knobs[8],  "kickTune",  "KICK TUNE");
    addKnob (knobs[9],  "kickDecay", "KICK DECAY");
    addKnob (knobs[10], "bassDrive", "808 DRIVE");
    addKnob (knobs[11], "tone",      "PAD TONE");
    addKnob (knobs[12], "pump",      "PUMP");
    addKnob (knobs[13], "reverb",    "REVERB");
    addKnob (knobs[14], "delay",     "DELAY");
    addKnob (knobs[15], "swing",     "SWING");
    // row 3: feel
    addKnob (knobs[16], "seed",     "SEED");
    addKnob (knobs[17], "human",    "HUMANIZE");
    addKnob (knobs[18], "melDens",  "MELODY DENSITY");
    addKnob (knobs[19], "chordOct", "CHORD OCT");
    addKnob (knobs[20], "melOct",   "MELODY OCT");
    addKnob (knobs[21], "bpm",      "FREE-RUN BPM");

    addToggle (toggles[0], "seqOn",    "SEQUENCER");
    addToggle (toggles[1], "chordsOn", "CHORDS");
    addToggle (toggles[2], "melodyOn", "MELODY");
    addToggle (toggles[3], "freeRun",  "FREE RUN");
    addToggle (toggles[4], "sound",    "SOUND");

    addAndMakeVisible (randomizeButton);
    addAndMakeVisible (resetGridButton);
    addAndMakeVisible (midiButton);

    randomizeButton.onClick = [this]
    {
        if (auto* seed = proc.apvts.getParameter ("seed"))
        {
            seed->beginChangeGesture();
            seed->setValueNotifyingHost (seed->convertTo0to1 ((float) (1 + juce::Random::getSystemRandom().nextInt (999))));
            seed->endChangeGesture();
        }
    };
    resetGridButton.onClick = [this] { proc.resetCustom(); repaint (gridArea); };

    midiButton.makeFile = [this]() -> juce::File
    {
        const int styleIdx = (int) proc.apvts.getRawParameterValue ("style")->load();
        const int seed = (int) proc.apvts.getRawParameterValue ("seed")->load();
        const juce::String name = juce::File::createLegalFileName (
            juce::String (kStyles[juce::jlimit (0, kNumStyles - 1, styleIdx)].name).upToFirstOccurrenceOf (" (", false, false)
            + "_seed" + juce::String (seed));
        auto f = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("BeatForge_" + name + ".mid");
        return proc.writeMidiFile (f, 8) ? f : juce::File();
    };

    setSize (780, 660);
    startTimerHz (30);
}

BeatForgeEditor::~BeatForgeEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

int BeatForgeEditor::gridSignature() const
{
    int sig = (int) proc.apvts.getRawParameterValue ("style")->load() * 7
            + (int) proc.apvts.getRawParameterValue ("bassPat")->load() * 131
            + (int) proc.apvts.getRawParameterValue ("seed")->load() * 977
            + (proc.isCustomActive() ? 1 : 0);
    if (proc.isCustomActive())
        for (int r = 0; r < 5; ++r)
            for (int c = 0; c < 16; ++c)
                sig = sig * 31 + (int) proc.getCell (r, c);
    return sig;
}

void BeatForgeEditor::timerCallback()
{
    const int step = proc.isRunning.load() ? proc.displayStep.load() : -1;
    const int sig = gridSignature();
    if (step != lastStep || sig != lastSignature)
    {
        lastStep = step;
        lastSignature = sig;
        repaint (gridArea);
    }
}

void BeatForgeEditor::resized()
{
    auto r = getLocalBounds().reduced (16);
    r.removeFromTop (34);                                   // title

    auto sel = r.removeFromTop (46);
    const int cw = sel.getWidth() / 6;
    for (int i = 0; i < 6; ++i)
    {
        auto cell = sel.removeFromLeft (cw).reduced (4, 0);
        combos[(size_t) i].label.setBounds (cell.removeFromTop (16));
        combos[(size_t) i].box.setBounds (cell.removeFromTop (26));
    }
    r.removeFromTop (8);

    gridArea = r.removeFromTop (150);
    r.removeFromTop (10);

    // one row of eight buttons
    auto bar = r.removeFromTop (30);
    const int bw = bar.getWidth() / 8;
    for (int i = 0; i < 5; ++i)
        toggles[(size_t) i].button.setBounds (bar.removeFromLeft (bw).reduced (3, 0));
    randomizeButton.setBounds (bar.removeFromLeft (bw).reduced (3, 0));
    resetGridButton.setBounds (bar.removeFromLeft (bw).reduced (3, 0));
    midiButton.setBounds (bar.reduced (3, 0));
    r.removeFromTop (6);

    // three rows of knobs: 8, 8, 6
    const int counts[3] = { 8, 8, 6 };
    int index = 0;
    for (int row = 0; row < 3; ++row)
    {
        auto line = r.removeFromTop (r.getHeight() / (3 - row));
        const int kw = line.getWidth() / 8;
        for (int c = 0; c < counts[row]; ++c)
        {
            auto cell = line.removeFromLeft (kw);
            auto& k = knobs[(size_t) index++];
            k.label.setBounds (cell.removeFromTop (16));
            k.slider.setBounds (cell);
        }
        if (row == 2) hintArea = line;
    }
}

//==============================================================================
bool BeatForgeEditor::cellAt (juce::Point<int> p, int& row, int& col) const
{
    auto inner = gridArea.reduced (10, 8);
    const int labelW = 56;
    const float cellW = (float) (inner.getWidth() - labelW) / 16.0f;
    const float rowH  = (float) inner.getHeight() / 6.0f;
    const float x = (float) (p.x - inner.getX() - labelW);
    const float y = (float) (p.y - inner.getY());
    if (x < 0.0f || y < 0.0f) return false;
    col = (int) (x / cellW);
    row = (int) (y / rowH);
    return col >= 0 && col < 16 && row >= 0 && row < 5;      // the 808 row follows the 808 pattern
}

void BeatForgeEditor::mouseDown (const juce::MouseEvent& e)
{
    int row = 0, col = 0;
    if (cellAt (e.getPosition(), row, col))
    {
        proc.editCell (row, col);
        repaint (gridArea);
    }
}

void BeatForgeEditor::paint (juce::Graphics& g)
{
    g.fillAll (BeatForgeLookAndFeel::bg());

    g.setColour (BeatForgeLookAndFeel::accent());
    g.setFont (juce::Font (juce::FontOptions (22.0f, juce::Font::bold)));
    g.drawText ("BEATFORGE", 20, 12, 300, 30, juce::Justification::centredLeft);

    g.setColour (BeatForgeLookAndFeel::dim());
    g.setFont (juce::Font (juce::FontOptions (12.0f)));
    g.drawText ("generative beat machine + MIDI generator  v3", 170, 18, 380, 20, juce::Justification::centredLeft);

    paintGrid (g, gridArea);

    if (! hintArea.isEmpty())
    {
        g.setColour (BeatForgeLookAndFeel::dim());
        g.setFont (juce::Font (juce::FontOptions (11.0f)));
        g.drawFittedText ("Click grid cells to edit the drums.\nMIDI OUT sends the notes to other\ninstruments. DRAG MIDI exports a file.",
                          hintArea.reduced (6, 10), juce::Justification::centredLeft, 4);
    }
}

void BeatForgeEditor::paintGrid (juce::Graphics& g, juce::Rectangle<int> area)
{
    const int styleIdx = juce::jlimit (0, kNumStyles - 1, (int) proc.apvts.getRawParameterValue ("style")->load());
    const StyleDef& st = kStyles[styleIdx];
    const int bassKind = (int) proc.apvts.getRawParameterValue ("bassPat")->load();
    const uint32_t seed = (uint32_t) proc.apvts.getRawParameterValue ("seed")->load();
    const BassPattern bp = makeBassPattern (bassKind, st, seed, 0);

    g.setColour (BeatForgeLookAndFeel::panel());
    g.fillRoundedRectangle (area.toFloat(), 8.0f);

    const char* names[6] = { "KICK", "SNARE", "CLAP", "HAT", "OPEN", "808" };

    auto inner = area.reduced (10, 8);
    const int labelW = 56;
    const float cellW = (float) (inner.getWidth() - labelW) / 16.0f;
    const float rowH  = (float) inner.getHeight() / 6.0f;

    for (int row = 0; row < 6; ++row)
    {
        const float y = (float) inner.getY() + (float) row * rowH;

        g.setColour (BeatForgeLookAndFeel::dim());
        g.setFont (juce::Font (juce::FontOptions (11.0f, juce::Font::bold)));
        g.drawText (names[row], inner.getX(), (int) y, labelW, (int) rowH, juce::Justification::centredLeft);

        for (int c = 0; c < 16; ++c)
        {
            juce::Rectangle<float> cell ((float) (inner.getX() + labelW) + (float) c * cellW + 1.5f, y + 2.0f,
                                         cellW - 3.0f, rowH - 4.0f);
            char ch = '.';
            if (row < 5) ch = proc.getCell (row, c);
            else for (int k = 0; k < bp.count; ++k) if (bp.n[k].step == c) ch = 'x';

            if (ch == 'x')      g.setColour (BeatForgeLookAndFeel::accent());
            else if (ch == 'o') g.setColour (BeatForgeLookAndFeel::accent().withAlpha (0.45f));
            else                g.setColour (((c / 4) % 2 == 0) ? juce::Colour (0xff262a33) : juce::Colour (0xff2e323d));
            g.fillRoundedRectangle (cell, 3.0f);
        }
    }

    if (proc.isCustomActive())
    {
        g.setColour (BeatForgeLookAndFeel::accent());
        g.setFont (juce::Font (juce::FontOptions (10.0f, juce::Font::bold)));
        g.drawText ("EDITED", area.getRight() - 70, area.getY() + 2, 62, 14, juce::Justification::centredRight);
    }

    if (lastStep >= 0)    // playhead
    {
        g.setColour (juce::Colours::white.withAlpha (0.18f));
        g.fillRoundedRectangle ((float) (inner.getX() + labelW) + (float) lastStep * cellW + 1.0f, (float) inner.getY(),
                                cellW - 2.0f, (float) inner.getHeight(), 3.0f);
    }
}
