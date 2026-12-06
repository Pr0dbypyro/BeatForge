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
    auto bounds = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (6.0f);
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
    tick.addRoundedRectangle (-1.5f, -radius + 6.0f, 3.0f, radius * 0.45f, 1.5f);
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
    g.setFont (juce::Font (juce::FontOptions (13.0f, juce::Font::bold)));
    g.drawText (b.getButtonText(), b.getLocalBounds(), juce::Justification::centred);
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

    // top row: levels
    addKnob (knobs[0],  "kickLvl",  "KICK");
    addKnob (knobs[1],  "snareLvl", "SNARE/CLAP");
    addKnob (knobs[2],  "hatLvl",   "HATS");
    addKnob (knobs[3],  "bassLvl",  "808");
    addKnob (knobs[4],  "chordLvl", "CHORDS");
    addKnob (knobs[5],  "melLvl",   "MELODY");
    addKnob (knobs[6],  "master",   "MASTER");
    // bottom row: feel and tuning
    addKnob (knobs[7],  "seed",     "SEED");
    addKnob (knobs[8],  "swing",    "SWING");
    addKnob (knobs[9],  "human",    "HUMANIZE");
    addKnob (knobs[10], "melDens",  "MELODY DENSITY");
    addKnob (knobs[11], "chordOct", "CHORD OCT");
    addKnob (knobs[12], "melOct",   "MELODY OCT");
    addKnob (knobs[13], "bpm",      "FREE-RUN BPM");

    addToggle (toggles[0], "seqOn",    "SEQUENCER");
    addToggle (toggles[1], "chordsOn", "CHORDS");
    addToggle (toggles[2], "melodyOn", "MELODY");
    addToggle (toggles[3], "freeRun",  "FREE RUN");

    setSize (780, 620);
    startTimerHz (30);
}

BeatForgeEditor::~BeatForgeEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void BeatForgeEditor::timerCallback()
{
    const int step = proc.isRunning.load() ? proc.displayStep.load() : -1;
    if (step != lastStep) { lastStep = step; repaint (gridArea); }
}

void BeatForgeEditor::resized()
{
    auto r = getLocalBounds().reduced (16);
    r.removeFromTop (34);                                   // title

    // selectors
    auto sel = r.removeFromTop (46);
    const int cw = sel.getWidth() / 5;
    for (int i = 0; i < 5; ++i)
    {
        auto cell = sel.removeFromLeft (cw).reduced (4, 0);
        combos[(size_t) i].label.setBounds (cell.removeFromTop (16));
        combos[(size_t) i].box.setBounds (cell.removeFromTop (26));
    }
    r.removeFromTop (8);

    // step grid
    gridArea = r.removeFromTop (150);
    r.removeFromTop (10);

    // toggles
    auto tg = r.removeFromTop (30);
    const int tw = tg.getWidth() / 4;
    for (int i = 0; i < 4; ++i)
        toggles[(size_t) i].button.setBounds (tg.removeFromLeft (tw).reduced (4, 0));
    r.removeFromTop (6);

    // two rows of seven knobs
    for (int row = 0; row < 2; ++row)
    {
        if (row == 1) r.removeFromTop (8);
        auto line = r.removeFromTop (r.getHeight() / (2 - row));
        const int kw = line.getWidth() / 7;
        for (int c = 0; c < 7; ++c)
        {
            auto cell = line.removeFromLeft (kw);
            auto& k = knobs[(size_t) (row * 7 + c)];
            k.label.setBounds (cell.removeFromTop (16));
            k.slider.setBounds (cell);
        }
    }
}

//==============================================================================
void BeatForgeEditor::paint (juce::Graphics& g)
{
    g.fillAll (BeatForgeLookAndFeel::bg());

    g.setColour (BeatForgeLookAndFeel::accent());
    g.setFont (juce::Font (juce::FontOptions (22.0f, juce::Font::bold)));
    g.drawText ("BEATFORGE", 20, 12, 300, 30, juce::Justification::centredLeft);

    g.setColour (BeatForgeLookAndFeel::dim());
    g.setFont (juce::Font (juce::FontOptions (12.0f)));
    g.drawText ("generative beat machine", 170, 18, 300, 20, juce::Justification::centredLeft);

    paintGrid (g, gridArea);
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
    const char* pats[6]  = { st.kick, st.snare, st.clap, st.hat, st.open, nullptr };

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
            if (pats[row] != nullptr) ch = pats[row][c];
            else for (int k = 0; k < bp.count; ++k) if (bp.n[k].step == c) ch = 'x';

            if (ch == 'x')      g.setColour (BeatForgeLookAndFeel::accent());
            else if (ch == 'o') g.setColour (BeatForgeLookAndFeel::accent().withAlpha (0.45f));
            else                g.setColour (((c / 4) % 2 == 0) ? juce::Colour (0xff262a33) : juce::Colour (0xff2e323d));
            g.fillRoundedRectangle (cell, 3.0f);
        }
    }

    if (lastStep >= 0)    // playhead
    {
        const int c = lastStep;
        g.setColour (juce::Colours::white.withAlpha (0.18f));
        g.fillRoundedRectangle ((float) (inner.getX() + labelW) + (float) c * cellW + 1.0f, (float) inner.getY(),
                                cellW - 2.0f, (float) inner.getHeight(), 3.0f);
    }
}
