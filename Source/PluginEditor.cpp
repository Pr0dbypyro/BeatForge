#include "PluginEditor.h"

using juce::Colour;
using juce::Graphics;
using juce::Rectangle;
static inline Colour Colours_white (float a) { return Colour (0xffffffff).withAlpha (a); }

//==============================================================================
// shared drawing helpers
//==============================================================================
namespace look
{
Colour layerColour (int layer)
{
    static const juce::uint32 c[gen::NumLayers] = {
        0xffff5c8a,   // snare   hot pink
        0xff36d1ff,   // hats    cyan
        0xff7b8cff,   // open    periwinkle
        0xffffa31a,   // 808     amber
        0xffff4fd8,   // lead    magenta
        0xffb074ff,   // synth   violet
        0xff4ff0b4,   // flute   mint
        0xffffd35c,   // piano   gold
        0xffa6e84c,   // pluck   lime
        0xff8ff0ff,   // bells   ice
        0xff5aa9ff,   // strings blue
        0xffff8f70,   // guitar  coral
    };
    return Colour (c[juce::jlimit (0, gen::NumLayers - 1, layer)]);
}

juce::Font font (float size, bool bold, float tracking)
{
    juce::Font f (juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain));
    return tracking != 0.0f ? f.withExtraKerningFactor (tracking) : f;
}

// soft neon glow made of stacked translucent rounded rectangles
void glow (Graphics& g, Rectangle<float> r, float corner, Colour c, float strength)
{
    if (strength <= 0.001f) return;
    for (int i = 7; i >= 1; --i)
    {
        const float e = (float) i * 1.7f;
        g.setColour (c.withAlpha (juce::jlimit (0.0f, 1.0f, strength * 0.42f / (float) (i * i + 1))));
        g.fillRoundedRectangle (r.expanded (e), corner + e);
    }
}

void drawDice (Graphics& g, Rectangle<float> r, Colour c, int face, float angle, bool filled)
{
    juce::Graphics::ScopedSaveState ss (g);
    g.addTransform (juce::AffineTransform::rotation (angle, r.getCentreX(), r.getCentreY()));
    const float corner = r.getWidth() * 0.26f;
    if (filled) { g.setColour (c.withAlpha (0.22f)); g.fillRoundedRectangle (r, corner); }
    g.setColour (c);
    g.drawRoundedRectangle (r.reduced (0.8f), corner, 1.6f);

    static const int pips[7][6] = { {}, {4,-1,-1,-1,-1,-1}, {0,8,-1,-1,-1,-1}, {0,4,8,-1,-1,-1},
                                    {0,2,6,8,-1,-1}, {0,2,4,6,8,-1}, {0,2,3,5,6,8} };
    const float cell = r.getWidth() / 4.0f;
    for (int k = 0; k < 6; ++k)
    {
        const int idx = pips[juce::jlimit (1, 6, face)][k];
        if (idx < 0) break;
        const float px = r.getX() + cell * (1.0f + (float) (idx % 3) * 1.0f);
        const float py = r.getY() + cell * (1.0f + (float) (idx / 3) * 1.0f);
        g.fillEllipse (px - cell * 0.2f, py - cell * 0.2f, cell * 0.4f, cell * 0.4f);
    }
}

// tiny vector icons, one per instrument (drawn inside a ~22 px square)
void drawIcon (Graphics& g, int layer, Rectangle<float> r, Colour c)
{
    g.setColour (c);
    const float x = r.getX(), y = r.getY(), w = r.getWidth(), h = r.getHeight();
    juce::Path p;
    const juce::PathStrokeType st (1.7f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
    switch (layer)
    {
        case gen::Snare:   // drum
            g.drawEllipse (x + 2, y + 4, w - 4, 6, 1.6f);
            p.startNewSubPath (x + 2, y + 7); p.lineTo (x + 2, y + h - 5); p.quadraticTo (x + w / 2, y + h - 1, x + w - 2, y + h - 5); p.lineTo (x + w - 2, y + 7);
            g.strokePath (p, st); break;
        case gen::Hat:     // closed cymbals on a stand
            g.fillEllipse (x + 2, y + 7, w - 4, 3.2f); g.fillEllipse (x + 2, y + 11, w - 4, 3.2f);
            g.drawLine (x + w / 2, y + 14, x + w / 2, y + h - 2, 1.6f); break;
        case gen::Open:    // open cymbals
            p.startNewSubPath (x + 2, y + 4); p.lineTo (x + w - 2, y + 7); g.strokePath (p, st);
            g.fillEllipse (x + 2, y + 11, w - 4, 3.2f);
            g.drawLine (x + w / 2, y + 14, x + w / 2, y + h - 2, 1.6f); break;
        case gen::Bass808: // sub wave
            p.startNewSubPath (x, y + h / 2);
            p.cubicTo (x + w * 0.2f, y - 2, x + w * 0.35f, y - 2, x + w * 0.5f, y + h / 2);
            p.cubicTo (x + w * 0.65f, y + h + 2, x + w * 0.8f, y + h + 2, x + w, y + h / 2);
            g.strokePath (p, st); break;
        case gen::Lead:    // saw
            p.startNewSubPath (x, y + h - 3); p.lineTo (x + w * 0.4f, y + 3); p.lineTo (x + w * 0.4f, y + h - 3);
            p.lineTo (x + w * 0.8f, y + 3); p.lineTo (x + w * 0.8f, y + h - 3); p.lineTo (x + w, y + h - 3);
            g.strokePath (p, st); break;
        case gen::Synth:   // arpeggio stairs
            p.startNewSubPath (x, y + h - 3);
            for (int i = 0; i < 4; ++i) { const float sx = x + w * (float) i / 4.0f, sy = y + h - 3 - (h - 6) * (float) i / 3.0f; p.lineTo (sx, sy); p.lineTo (sx + w / 4.0f, sy); }
            g.strokePath (p, st); break;
        case gen::Flute:   // tube with holes
            g.drawRoundedRectangle (x, y + h / 2 - 3.5f, w, 7, 3.5f, 1.6f);
            for (int i = 0; i < 3; ++i) g.fillEllipse (x + 5 + (float) i * 5.5f, y + h / 2 - 1.3f, 2.6f, 2.6f);
            break;
        case gen::Piano:   // keys
            g.drawRoundedRectangle (x + 1, y + 3, w - 2, h - 6, 2.5f, 1.5f);
            g.drawLine (x + w / 3, y + 3, x + w / 3, y + h - 3, 1.2f); g.drawLine (x + 2 * w / 3, y + 3, x + 2 * w / 3, y + h - 3, 1.2f);
            g.fillRect (x + w / 3 - 2, y + 3, 4.0f, h * 0.5f); g.fillRect (x + 2 * w / 3 - 2, y + 3, 4.0f, h * 0.5f); break;
        case gen::Pluck:   // plucked string
            p.startNewSubPath (x, y + h / 2); p.quadraticTo (x + w / 2, y - 2, x + w, y + h / 2);
            g.strokePath (p, st); g.fillEllipse (x + w / 2 - 2.2f, y + 3, 4.4f, 4.4f); break;
        case gen::Bells:   // bell
            p.startNewSubPath (x + 3, y + h - 5); p.quadraticTo (x + 5, y + h * 0.55f, x + 6, y + h * 0.4f);
            p.cubicTo (x + 6, y + 1, x + w - 6, y + 1, x + w - 6, y + h * 0.4f);
            p.quadraticTo (x + w - 5, y + h * 0.55f, x + w - 3, y + h - 5); p.closeSubPath();
            g.strokePath (p, st); g.fillEllipse (x + w / 2 - 2, y + h - 5, 4, 4); break;
        case gen::Strings: // flowing lines
            for (int k = 0; k < 3; ++k)
            {
                juce::Path q; const float yy = y + 4 + (float) k * 6.0f;
                q.startNewSubPath (x, yy); q.cubicTo (x + w * 0.3f, yy - 4, x + w * 0.6f, yy + 4, x + w, yy);
                g.strokePath (q, st);
            }
            break;
        default:           // guitar
            g.drawEllipse (x + 2, y + h * 0.45f, w * 0.55f, h * 0.5f, 1.6f);
            g.drawLine (x + w * 0.5f, y + h * 0.55f, x + w - 2, y + 2, 1.7f); break;
    }
}
} // namespace look

//==============================================================================
// look and feel (combo boxes / menus)
//==============================================================================
NeonLookAndFeel::NeonLookAndFeel()
{
    setColour (juce::PopupMenu::backgroundColourId, Colour (0xf0140f30));
    setColour (juce::PopupMenu::textColourId, Colour (0xffeef0ff));
    setColour (juce::PopupMenu::highlightedBackgroundColourId, Colour (0xffff4fd8));
    setColour (juce::PopupMenu::highlightedTextColourId, Colour (0xff10081f));
    setColour (juce::ComboBox::textColourId, Colour (0xffeef0ff));
    setColour (juce::Label::textColourId, Colour (0xffeef0ff));
}

void NeonLookAndFeel::drawComboBox (Graphics& g, int w, int h, bool down, int, int, int, int, juce::ComboBox&)
{
    auto r = Rectangle<float> (0, 0, (float) w, (float) h).reduced (1.5f);
    g.setColour (Colour (0xcc120d2c));
    g.fillRoundedRectangle (r, 10.0f);
    g.setGradientFill (juce::ColourGradient (Colour (down ? 0xffff4fd8 : 0x88ff4fd8), r.getX(), 0, Colour (down ? 0xff36d1ff : 0x8836d1ff), r.getRight(), 0, false));
    g.drawRoundedRectangle (r, 10.0f, 1.2f);
    juce::Path chev;
    const float cx = r.getRight() - 14.0f, cy = r.getCentreY();
    chev.startNewSubPath (cx - 4, cy - 2); chev.lineTo (cx, cy + 2); chev.lineTo (cx + 4, cy - 2);
    g.setColour (Colour (0xff36d1ff));
    g.strokePath (chev, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}
juce::Font NeonLookAndFeel::getComboBoxFont (juce::ComboBox&) { return look::font (13.0f, true, 0.04f); }
juce::Font NeonLookAndFeel::getPopupMenuFont() { return look::font (13.0f, true, 0.03f); }
void NeonLookAndFeel::drawPopupMenuBackground (Graphics& g, int w, int h)
{
    auto r = Rectangle<float> (0, 0, (float) w, (float) h);
    g.setColour (Colour (0xf0140f30)); g.fillRoundedRectangle (r, 10.0f);
    g.setColour (Colour (0x66b074ff)); g.drawRoundedRectangle (r.reduced (0.8f), 10.0f, 1.2f);
}

//==============================================================================
// file dragging
//==============================================================================
bool FileDragger::drag (const juce::MouseEvent& e, juce::Component* source, const StatusFn& status)
{
    if (started || e.getDistanceFromDragStart() <= 6) return false;
    if (! pending.existsAsFile())
    {
        if (status) status ("Could not write the MIDI file.");
        return false;
    }
    started = true;
    if (status) status ("Dragging " + pending.getFileName() + "  -  drop it on the channel rack");
    juce::DragAndDropContainer::performExternalDragDropOfFiles ({ pending.getFullPathName() }, false, source, nullptr);
    return true;
}

bool FileDragger::up (const StatusFn& status)
{
    if (started) return false;
    const bool ok = pending.existsAsFile();
    if (status) status (ok ? "Saved " + pending.getFullPathName() : "Could not write the MIDI file.");
    return ok;
}

//==============================================================================
// LayerCard
//==============================================================================
LayerCard::LayerCard (BeatForgeProcessor& p, int l, StatusFn s)
    : proc (p), layer (l), col (look::layerColour (l)), status (std::move (s))
{
    lastSeed = proc.seedOf (layer);
    lastSig = proc.clipSignature (layer, true);
    lastSigNoDensity = proc.clipSignature (layer, false);
    clip = proc.clipFor (layer);
    bars = proc.numBars();
}

void LayerCard::resized()
{
    const auto b = getLocalBounds().toFloat().reduced (3.0f);
    const bool tall = kLayers[layer].group == 0;
    onR   = { b.getRight() - 12.0f - 20.0f - 28.0f, b.getY() + 11.0f, 20.0f, 20.0f };
    lockR = { b.getRight() - 12.0f - 20.0f, b.getY() + 11.0f, 20.0f, 20.0f };
    clipR = { b.getX() + 12.0f, b.getY() + 44.0f, b.getWidth() - 24.0f, tall ? 74.0f : 54.0f };
    const float y0 = clipR.getBottom() + 9.0f;
    diceR = { b.getRight() - 12.0f - 38.0f, y0, 38.0f, 38.0f };
    densR = { b.getX() + 12.0f, y0 + 17.0f, b.getWidth() - 24.0f - 50.0f, 8.0f };
}

LayerCard::Hot LayerCard::regionAt (juce::Point<float> p) const
{
    if (diceR.expanded (3).contains (p)) return Dice;
    if (lockR.expanded (4).contains (p)) return Lock;
    if (onR.expanded (4).contains (p)) return On;
    if (densR.expanded (4, 9).contains (p)) return Dens;
    if (clipR.contains (p)) return ClipArea;
    return None;
}

void LayerCard::setBoolParam (const juce::String& id, bool v)
{
    if (auto* prm = proc.apvts.getParameter (id))
    {
        prm->beginChangeGesture();
        prm->setValueNotifyingHost (v ? 1.0f : 0.0f);
        prm->endChangeGesture();
    }
}

void LayerCard::setDensityFrom (float x)
{
    const float v = juce::jlimit (0.0f, 1.0f, (x - densR.getX()) / densR.getWidth());
    if (auto* prm = proc.apvts.getParameter (juce::String (kLayers[layer].id) + "Dens"))
        prm->setValueNotifyingHost (v);
    sync();
}

void LayerCard::startRoll (float delay)
{
    rollDelay = delay;
    rollT = 0.0f;
    startTimerHz (30);
}

// called ~15x per second by the editor: notices a new seed, new chords, new settings
void LayerCard::sync()
{
    const uint64_t sigAll = proc.clipSignature (layer, true);
    if (sigAll == lastSig) return;

    clip = proc.clipFor (layer);
    bars = proc.numBars();
    const uint32_t seed = proc.seedOf (layer);
    const bool rerolled = (seed != lastSeed) || (proc.clipSignature (layer, false) != lastSigNoDensity);
    lastSeed = seed;
    lastSig = sigAll;
    lastSigNoDensity = proc.clipSignature (layer, false);
    if (rerolled) { startRoll (pendingDelay); pendingDelay = 0.0f; }
    repaint();
}

void LayerCard::timerCallback()
{
    const float dt = 1.0f / 30.0f;
    if (rollDelay > 0.0f) rollDelay -= dt;
    else if (rollT < 1.0f) rollT = juce::jmin (1.0f, rollT + dt / 0.8f);

    const float target = (hot != None) ? 1.0f : 0.0f;
    hoverA += (target - hoverA) * 0.25f;
    if (rollT < 1.0f && rollDelay <= 0.0f && (juce::Time::getMillisecondCounter() / 70) % 2 == 0)
        dieFace = 1 + (int) (juce::Time::getMillisecondCounter() / 70 * 7 % 6);

    if (rollT >= 1.0f && rollDelay <= 0.0f && std::abs (hoverA - target) < 0.02f) { hoverA = target; stopTimer(); }
    repaint();
}

//---------------------------------------------------------------- mouse
void LayerCard::mouseMove (const juce::MouseEvent& e)
{
    const Hot h = regionAt (e.position);
    if (h == hot) return;
    hot = h;
    static const char* hints[] = { "", "Grab this clip and drop it on the channel rack  -  or click to save it as a file",
                                   "Roll a brand new random pattern for this layer", "Lock: GENERATE ALL will leave this layer alone",
                                   "Include this layer in DRAG ALL", "How busy the pattern is" };
    if (status) status (hints[(int) h]);
    setMouseCursor (h == ClipArea ? juce::MouseCursor::DraggingHandCursor
                   : h == None ? juce::MouseCursor::NormalCursor : juce::MouseCursor::PointingHandCursor);
    startTimerHz (30);
}

void LayerCard::mouseExit (const juce::MouseEvent&)
{
    hot = None;
    startTimerHz (30);
}

void LayerCard::mouseDown (const juce::MouseEvent& e)
{
    const Hot h = regionAt (e.position);
    downHot = h;
    switch (h)
    {
        case Dice:
            proc.rollLayer (layer);
            sync();
            break;
        case Lock: setBoolParam (juce::String (kLayers[layer].id) + "Lock", ! proc.layerLocked (layer)); repaint(); break;
        case On:   setBoolParam (juce::String (kLayers[layer].id) + "On", ! proc.layerOn (layer)); repaint(); break;
        case Dens:
            draggingDensity = true;
            if (auto* prm = proc.apvts.getParameter (juce::String (kLayers[layer].id) + "Dens")) prm->beginChangeGesture();
            setDensityFrom (e.position.x);
            break;
        case ClipArea:
        {
            const auto f = proc.fileForLayer (layer);
            dragger.down (proc.writeLayerFile (layer, f) ? f : juce::File());
            break;
        }
        default: break;
    }
}

void LayerCard::mouseDrag (const juce::MouseEvent& e)
{
    if (draggingDensity) setDensityFrom (e.position.x);
    else if (downHot == ClipArea) dragger.drag (e, this, status);
}

void LayerCard::mouseUp (const juce::MouseEvent&)
{
    if (draggingDensity)
    {
        draggingDensity = false;
        if (auto* prm = proc.apvts.getParameter (juce::String (kLayers[layer].id) + "Dens")) prm->endChangeGesture();
    }
    else if (downHot == ClipArea) dragger.up (status);
    downHot = None;
}

//---------------------------------------------------------------- painting
void LayerCard::paintClip (Graphics& g, Rectangle<float> r)
{
    const bool on = proc.layerOn (layer);
    const float alphaAll = on ? 1.0f : 0.32f;
    const float roll = rollDelay > 0.0f ? 0.0f : rollT;

    g.setColour (Colour (0xff06051a).withAlpha (0.92f));
    g.fillRoundedRectangle (r, 9.0f);

    // header strip
    auto head = r.withHeight (16.0f);
    g.setColour (col.withAlpha (0.16f * alphaAll));
    g.fillRoundedRectangle (head.withBottom (head.getBottom() + 4).withTop (head.getY()), 9.0f);
    g.setColour (Colour (0xff06051a).withAlpha (0.92f));
    g.fillRect (head.getX(), head.getBottom(), head.getWidth(), 6.0f);
    g.setColour (col.withAlpha (0.95f * alphaAll));
    g.setFont (look::font (9.5f, true, 0.1f));
    g.drawText (juce::String (bars) + (bars == 1 ? " BAR" : " BARS") + "  /  " + juce::String ((int) clip.size()) + " NOTES",
                head.reduced (8, 0), juce::Justification::centredLeft);
    // grip dots + hint
    g.setColour (col.withAlpha (0.8f * alphaAll));
    g.setFont (look::font (9.0f, true, 0.12f));
    g.drawText ("DRAG", head.reduced (22, 0), juce::Justification::centredRight);
    for (int i = 0; i < 3; ++i) for (int j = 0; j < 2; ++j)
        g.fillEllipse (head.getRight() - 15.0f + (float) j * 4.0f, head.getY() + 4.0f + (float) i * 3.2f, 1.9f, 1.9f);

    // note area
    auto area = r.withTrimmedTop (18.0f).reduced (6.0f, 4.0f);
    const float total = (float) (bars * gen::BAR);

    for (int b = 1; b < bars; ++b)                                          // bar lines
    {
        g.setColour (Colour (0x16ffffff));
        g.fillRect (area.getX() + area.getWidth() * (float) b / (float) bars - 0.5f, area.getY(), 1.0f, area.getHeight());
    }
    if (bars <= 4)
        for (int b = 0; b < bars * 4; ++b)
        {
            g.setColour (Colour (0x0affffff));
            g.fillRect (area.getX() + area.getWidth() * (float) b / (float) (bars * 4) - 0.5f, area.getY(), 1.0f, area.getHeight());
        }

    if (clip.empty()) return;

    int lo = 127, hi = 0;
    for (auto& n : clip) { lo = std::min (lo, n.pitch); hi = std::max (hi, n.pitch); }
    const int span = std::max (12, hi - lo + 1);
    const float mid = (float) (hi + lo) * 0.5f;
    const bool drums = kLayers[layer].group == 0 && layer != gen::Bass808;

    for (const auto& n : clip)
    {
        const float xf = (float) n.tick / total;
        const float vis = juce::jlimit (0.0f, 1.0f, roll * 1.7f - xf * 0.95f);
        if (vis <= 0.0f) continue;
        const float x = area.getX() + area.getWidth() * xf;
        const float vf = (float) n.vel / 127.0f;
        const float wNote = std::max (2.0f, area.getWidth() * (float) n.len / total - 0.6f);

        Rectangle<float> nr;
        if (drums)
        {
            const float hgt = std::max (3.0f, area.getHeight() * (0.25f + 0.75f * vf));
            nr = { x, area.getBottom() - hgt * vis, 2.4f, hgt * vis };
        }
        else
        {
            const float rowH = area.getHeight() / (float) span;
            const float yc = area.getBottom() - ((float) n.pitch - (mid - (float) span * 0.5f) + 0.5f) * rowH;
            const float hgt = juce::jlimit (2.6f, 7.0f, rowH * 0.95f);
            nr = { x, yc - hgt * 0.5f + (1.0f - vis) * 5.0f, wNote, hgt };
        }
        g.setColour (col.withAlpha (0.20f * vis * alphaAll));
        g.fillRoundedRectangle (nr.expanded (1.6f), 2.5f);
        g.setColour (col.brighter (0.2f * vf).withAlpha ((0.55f + 0.45f * vf) * vis * alphaAll));
        g.fillRoundedRectangle (nr, 1.5f);
    }

    if (roll < 1.0f && rollDelay <= 0.0f)                                   // scanning line while a new clip is drawn in
    {
        const float sx = area.getX() + area.getWidth() * juce::jlimit (0.0f, 1.0f, roll * 1.05f);
        g.setColour (Colours_white (0.55f * (1.0f - roll)));
        g.fillRect (sx - 1.0f, area.getY() - 2.0f, 2.0f, area.getHeight() + 4.0f);
        g.setColour (col.withAlpha (0.22f * (1.0f - roll)));
        g.fillRect (sx - 7.0f, area.getY() - 2.0f, 14.0f, area.getHeight() + 4.0f);
    }
}

void LayerCard::paint (Graphics& g)
{
    const auto b = getLocalBounds().toFloat().reduced (3.0f);
    const bool on = proc.layerOn (layer), locked = proc.layerLocked (layer);
    const bool rolling = rollT < 1.0f && rollDelay <= 0.0f;

    look::glow (g, b, 14.0f, col, 0.10f + 0.38f * hoverA + (rolling ? 0.55f * (1.0f - rollT) : 0.0f) + (locked ? 0.06f : 0.0f));

    g.setColour (Colour (0xff0b091f).withAlpha (0.88f));
    g.fillRoundedRectangle (b, 14.0f);
    g.setGradientFill (juce::ColourGradient (col.withAlpha (0.17f), b.getX(), b.getY(), col.withAlpha (0.015f), b.getX(), b.getBottom(), false));
    g.fillRoundedRectangle (b, 14.0f);
    g.setGradientFill (juce::ColourGradient (col.withAlpha (0.80f), b.getX(), b.getY(), col.withAlpha (0.16f), b.getRight(), b.getBottom(), false));
    g.drawRoundedRectangle (b, 14.0f, 1.3f);
    g.setColour (Colour (0x18ffffff));
    g.drawLine (b.getX() + 14.0f, b.getY() + 1.5f, b.getRight() - 14.0f, b.getY() + 1.5f, 1.0f);

    // title row
    const float dimA = on ? 1.0f : 0.4f;
    look::drawIcon (g, layer, { b.getX() + 12.0f, b.getY() + 10.0f, 22.0f, 22.0f }, col.withAlpha (dimA));
    g.setColour (Colour (0xffeef0ff).withAlpha (dimA));
    g.setFont (look::font (13.5f, true, 0.12f));
    g.drawText (kLayers[layer].name, (int) (b.getX() + 42.0f), (int) (b.getY() + 8.0f), 110, 16, juce::Justification::centredLeft);
    g.setColour (Colour (0xff8d8fb8).withAlpha (dimA));
    g.setFont (look::font (9.5f, false, 0.03f));
    g.drawText (kLayers[layer].tagline, (int) (b.getX() + 42.0f), (int) (b.getY() + 23.0f), (int) (b.getWidth() - 100.0f), 12, juce::Justification::centredLeft);

    // power (include) toggle
    {
        const auto c = onR.getCentre();
        const bool hv = hot == On;
        if (on) look::glow (g, onR.reduced (5.0f), 5.0f, col, 0.35f);       // glow first: it changes the current colour
        g.setColour (on ? col : Colour (0xff6b6d94));
        juce::Path arc; arc.addCentredArc (c.x, c.y + 0.5f, 6.0f, 6.0f, 0.0f, 0.65f, 5.63f, true);
        arc.startNewSubPath (c.x, c.y - 7.0f); arc.lineTo (c.x, c.y - 1.0f);
        g.strokePath (arc, juce::PathStrokeType (hv ? 2.2f : 1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    // lock
    {
        const auto c = lockR.getCentre();
        g.setColour (locked ? Colour (0xffffd35c) : Colour (0xff6b6d94));
        g.fillRoundedRectangle (c.x - 6.0f, c.y - 1.0f, 12.0f, 9.0f, 2.0f);
        juce::Path sh;
        if (locked) { sh.startNewSubPath (c.x - 3.6f, c.y - 1.0f); sh.lineTo (c.x - 3.6f, c.y - 4.0f); sh.quadraticTo (c.x, c.y - 9.5f, c.x + 3.6f, c.y - 4.0f); sh.lineTo (c.x + 3.6f, c.y - 1.0f); }
        else        { sh.startNewSubPath (c.x - 3.6f, c.y - 1.0f); sh.lineTo (c.x - 3.6f, c.y - 4.0f); sh.quadraticTo (c.x - 1.0f, c.y - 9.5f, c.x + 2.5f, c.y - 6.5f); }
        g.strokePath (sh, juce::PathStrokeType (1.7f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    paintClip (g, clipR);

    // density slider
    {
        const float v = proc.layerDensity (layer);
        g.setColour (Colour (0xff8d8fb8));
        g.setFont (look::font (8.5f, true, 0.12f));
        g.drawText ("DENSITY", (int) densR.getX(), (int) densR.getY() - 14, 60, 11, juce::Justification::centredLeft);
        g.drawText (juce::String ((int) std::lround (v * 100.0f)), (int) densR.getRight() - 40, (int) densR.getY() - 14, 40, 11, juce::Justification::centredRight);
        g.setColour (Colour (0xff1b1840));
        g.fillRoundedRectangle (densR, 4.0f);
        auto fill = densR.withWidth (std::max (4.0f, densR.getWidth() * v));
        g.setGradientFill (juce::ColourGradient (col.withAlpha (0.35f), fill.getX(), 0, col, fill.getRight(), 0, false));
        g.fillRoundedRectangle (fill, 4.0f);
        const float kx = densR.getX() + densR.getWidth() * v;
        look::glow (g, Rectangle<float> (kx - 3, densR.getCentreY() - 3, 6, 6), 3.0f, col, 0.5f + 0.5f * hoverA);
        g.setColour (Colour (0xffffffff));
        g.fillEllipse (kx - 4.5f, densR.getCentreY() - 4.5f, 9.0f, 9.0f);
        g.setColour (col);
        g.fillEllipse (kx - 2.5f, densR.getCentreY() - 2.5f, 5.0f, 5.0f);

        g.setColour (Colour (0xff6b6d94));
        g.setFont (look::font (8.5f, false, 0.05f));
        g.drawText ("seed " + juce::String ((int) proc.seedOf (layer)), (int) densR.getX(), (int) densR.getBottom() + 5, 110, 11, juce::Justification::centredLeft);
    }

    // dice
    {
        const bool hv = hot == Dice;
        const float angle = rolling ? (1.0f - std::pow (1.0f - rollT, 3.0f)) * 9.42f : 0.0f;
        if (hv || rolling) look::glow (g, diceR.reduced (4.0f), 8.0f, col, rolling ? 0.7f : 0.45f);
        look::drawDice (g, diceR.reduced (5.0f), col, rolling ? dieFace : 5, angle, hv || rolling);
    }
}

//==============================================================================
// header widgets
//==============================================================================
void GlowButton::paint (Graphics& g)
{
    auto b = getLocalBounds().toFloat().reduced (8.0f);
    const float pulse = 0.5f + 0.5f * std::sin (phase * 1.6f);
    look::glow (g, b, b.getHeight() / 2, Colour (0xffff4fd8), 0.45f + 0.30f * pulse + (hover ? 0.35f : 0.0f));

    juce::ColourGradient grad (Colour (0xffff4fd8), b.getX(), 0, Colour (0xff36d1ff), b.getRight(), 0, false);
    grad.addColour (juce::jlimit (0.2, 0.8, 0.5 + 0.3 * std::sin (phase)), Colour (0xff8a5cff));
    g.setGradientFill (grad);
    g.fillRoundedRectangle (b, b.getHeight() / 2);
    g.setColour (Colour (hover ? 0x30ffffff : 0x1affffff));
    g.fillRoundedRectangle (b.withHeight (b.getHeight() * 0.48f).reduced (3.0f, 1.0f), b.getHeight() / 4);

    if (ripple > 0.0f)
    {
        const float rr = ripple * b.getWidth() * 0.6f;
        g.setColour (Colours_white (0.35f * (1.0f - ripple)));
        g.fillEllipse (b.getCentreX() - rr, b.getCentreY() - rr, rr * 2, rr * 2);
    }

    look::drawDice (g, Rectangle<float> (b.getX() + 20.0f, b.getCentreY() - 10.0f, 20.0f, 20.0f), Colour (0xff10081f), 5, ripple * 6.28f, false);
    g.setColour (Colour (0xff10081f));
    g.setFont (look::font (16.0f, true, 0.14f));
    g.drawText (text, b.withTrimmedLeft (36.0f), juce::Justification::centred);
}

void IconButton::paint (Graphics& g)
{
    auto b = getLocalBounds().toFloat().reduced (5.0f);
    if (hover) look::glow (g, b, 8.0f, colour, 0.5f);
    look::drawDice (g, b, colour, 6, spin * 6.28f, hover);
}

void DragAllButton::paint (Graphics& g)
{
    auto b = getLocalBounds().toFloat().reduced (8.0f);
    if (flash > 0.0f) flash = std::max (0.0f, flash - 0.05f);
    look::glow (g, b, b.getHeight() / 2, Colour (0xff36d1ff), 0.12f + (hover ? 0.4f : 0.0f) + flash * 0.5f);
    g.setColour (Colour (0xe0120d2c));
    g.fillRoundedRectangle (b, b.getHeight() / 2);
    g.setGradientFill (juce::ColourGradient (Colour (0xffff4fd8), b.getX(), 0, Colour (0xff36d1ff), b.getRight(), 0, false));
    g.drawRoundedRectangle (b, b.getHeight() / 2, 1.5f);

    g.setColour (Colour (0xff36d1ff));
    for (int i = 0; i < 3; ++i) for (int j = 0; j < 2; ++j)
        g.fillEllipse (b.getX() + 18.0f + (float) j * 5.0f, b.getCentreY() - 8.0f + (float) i * 6.0f, 2.4f, 2.4f);
    g.setColour (Colour (0xffeef0ff));
    g.setFont (look::font (15.0f, true, 0.14f));
    g.drawText ("DRAG ALL", b.withTrimmedLeft (36.0f).withTrimmedBottom (10.0f), juce::Justification::centredLeft);
    g.setColour (Colour (0xff8d8fb8));
    g.setFont (look::font (9.0f, false, 0.05f));
    g.drawText ("every layer  /  one MIDI file", b.withTrimmedLeft (36.0f).withTrimmedTop (22.0f), juce::Justification::centredLeft);
    if (flash > 0.0f) repaint();
}

void ValueBox::paint (Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    g.setColour (Colour (0xff8d8fb8));
    g.setFont (look::font (9.0f, true, 0.14f));
    g.drawText ("FALLBACK TEMPO", b.removeFromTop (14.0f), juce::Justification::centredLeft);
    auto r = b.reduced (1.5f);
    g.setColour (Colour (0xcc120d2c));
    g.fillRoundedRectangle (r, 10.0f);
    g.setGradientFill (juce::ColourGradient (Colour (0x88ff4fd8), r.getX(), 0, Colour (0x8836d1ff), r.getRight(), 0, false));
    g.drawRoundedRectangle (r, 10.0f, 1.2f);
    g.setColour (Colour (0xffeef0ff));
    g.setFont (look::font (14.0f, true, 0.04f));
    g.drawText (juce::String ((int) std::lround (param->convertFrom0to1 (param->getValue()))) + " BPM", r.reduced (12, 0), juce::Justification::centredLeft);
    g.setColour (Colour (0xff36d1ff));
    g.setFont (look::font (10.0f, true));
    g.drawText ("<>", r.reduced (10, 0), juce::Justification::centredRight);
}

//==============================================================================
// the editor
//==============================================================================
BeatForgeEditor::BeatForgeEditor (BeatForgeProcessor& p)
    : AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&laf);

    static const char* ids[3] = { "key", "scale", "bars" };
    for (int i = 0; i < 3; ++i)
    {
        if (auto* pc = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (ids[i])))
            combos[(size_t) i].box.addItemList (pc->choices, 1);
        combos[(size_t) i].att = std::make_unique<ComboAtt> (proc.apvts, ids[i], combos[(size_t) i].box);
        addAndMakeVisible (combos[(size_t) i].box);
    }

    tempoBox = std::make_unique<ValueBox> (dynamic_cast<juce::RangedAudioParameter*> (proc.apvts.getParameter ("bpm")));
    addAndMakeVisible (*tempoBox);

    addAndMakeVisible (generateButton);
    generateButton.onClick = [this] { generateAll(); };

    dragAll.makeFile = [this]() -> juce::File
    {
        const auto f = proc.fileForAll();
        return proc.writeAllFile (f) ? f : juce::File();
    };
    dragAll.status = [this] (const juce::String& s) { setStatus (s); };
    addAndMakeVisible (dragAll);

    harmonyDice.onClick = [this]
    {
        for (int i = 0; i < gen::NumLayers; ++i) cards[(size_t) i]->setRollDelay (0.03f * (float) i);
        proc.rollHarmony();
        setStatus ("New chord progression: every unlocked layer was re-harmonised.");
    };
    addAndMakeVisible (harmonyDice);

    for (int i = 0; i < gen::NumLayers; ++i)
    {
        cards[(size_t) i] = std::make_unique<LayerCard> (proc, i, [this] (const juce::String& s) { setStatus (s); });
        addAndMakeVisible (*cards[(size_t) i]);
    }

    chords = proc.chordNames();
    setSize (920, 742);
    startTimerHz (15);
}

BeatForgeEditor::~BeatForgeEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void BeatForgeEditor::generateAll()
{
    for (int i = 0; i < gen::NumLayers; ++i) cards[(size_t) i]->setRollDelay (0.05f * (float) i);
    proc.rollAll();
    for (auto& c : cards) c->sync();
    setStatus ("Everything re-rolled. Locked layers kept their notes.");
}

void BeatForgeEditor::setStatus (const juce::String& s)
{
    if (s.isEmpty() || s == status) return;
    status = s;
    repaint (footerArea);
}

void BeatForgeEditor::timerCallback()
{
    for (auto& c : cards) c->sync();
    const auto names = proc.chordNames();
    if (names != chords) { chords = names; repaint (chipsArea); }
    phase += 0.09f;
    repaint (titleArea);
}

void BeatForgeEditor::buildBackground()
{
    const int w = getWidth(), h = getHeight();
    background = juce::Image (juce::Image::RGB, w, h, true);
    Graphics g (background);
    g.setGradientFill (juce::ColourGradient (Colour (0xff070612), 0, 0, Colour (0xff060b1c), 0, (float) h, false));
    g.fillAll();

    auto blob = [&] (float cx, float cy, float r, Colour c, float a)
    {
        g.setGradientFill (juce::ColourGradient (c.withAlpha (a), cx, cy, c.withAlpha (0.0f), cx + r, cy, true));
        g.fillEllipse (cx - r, cy - r, r * 2, r * 2);
    };
    blob ((float) w * 0.10f, (float) h * 0.06f, 460.0f, Colour (0xffff4fd8), 0.24f);
    blob ((float) w * 0.92f, (float) h * 0.20f, 420.0f, Colour (0xff36d1ff), 0.17f);
    blob ((float) w * 0.45f, (float) h * 0.55f, 380.0f, Colour (0xff6a3cff), 0.16f);
    blob ((float) w * 0.12f, (float) h * 0.95f, 420.0f, Colour (0xff6a3cff), 0.20f);
    blob ((float) w * 0.95f, (float) h * 0.92f, 360.0f, Colour (0xffffa31a), 0.10f);

    juce::Random rnd (11);                                          // star dust
    for (int i = 0; i < 190; ++i)
    {
        const float x = rnd.nextFloat() * (float) w, y = rnd.nextFloat() * (float) h, s = 0.6f + rnd.nextFloat() * 1.3f;
        g.setColour (Colour (0xffffffff).withAlpha (0.05f + rnd.nextFloat() * 0.22f));
        g.fillEllipse (x, y, s, s);
    }

    g.setGradientFill (juce::ColourGradient (Colour (0x00000000), (float) w * 0.5f, (float) h * 0.5f, Colour (0x88000000), 0, 0, true));
    g.fillAll();                                                    // vignette
}

void BeatForgeEditor::resized()
{
    buildBackground();

    const int W = getWidth(), m = 24;
    titleArea = { m, 14, 360, 70 };

    // right side of the header
    generateButton.setBounds (W - m - 262, 14, 270, 70);
    dragAll.setBounds (W - m - 262 - 214, 14, 220, 70);

    // global controls
    const int cy = 104;
    combos[0].box.setBounds (m, cy, 92, 30);
    combos[1].box.setBounds (m + 102, cy, 170, 30);
    combos[2].box.setBounds (m + 282, cy, 100, 30);
    tempoBox->setBounds (m + 392, cy - 14, 130, 44);
    chipsArea = { m + 548, cy - 18, W - 2 * m - 548 - 40, 52 };
    harmonyDice.setBounds (W - m - 36, cy - 3, 36, 36);

    rhythmLabel = { m, 150, W - 2 * m, 18 };
    const int gap = 12, cw = (W - 2 * m - 3 * gap) / 4;
    int y = 172;
    for (int i = 0; i < 4; ++i) cards[(size_t) i]->setBounds (m + i * (cw + gap) - 3, y - 3, cw + 6, 176 + 6);
    y += 176 + 10;
    melodyLabel = { m, y, W - 2 * m, 18 };
    y += 22;
    for (int i = 0; i < 8; ++i)
    {
        const int row = i / 4, col = i % 4;
        cards[(size_t) (4 + i)]->setBounds (m + col * (cw + gap) - 3, y + row * (150 + 10) - 3, cw + 6, 150 + 6);
    }
    footerArea = { m, getHeight() - 28, W - 2 * m, 20 };
}

void BeatForgeEditor::paintHeader (Graphics& g)
{
    // logo: gradient text that slowly shimmers, with a soft glow
    if (titlePath.isEmpty())
    {
        juce::GlyphArrangement ga;
        ga.addLineOfText (look::font (40.0f, true, 0.10f), "BEATFORGE", 0.0f, 0.0f);
        ga.createPath (titlePath);
        titlePath.applyTransform (juce::AffineTransform::translation ((float) titleArea.getX() + 4.0f, (float) titleArea.getY() + 40.0f));
    }
    for (int i = 4; i >= 1; --i)
    {
        g.setColour (Colour (0xffff4fd8).withAlpha (0.05f));
        g.strokePath (titlePath, juce::PathStrokeType ((float) i * 3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    const auto tb = titlePath.getBounds();
    const float shift = std::fmod (phase * 18.0f, tb.getWidth() * 2.0f) - tb.getWidth() * 0.5f;
    juce::ColourGradient grad (Colour (0xffff4fd8), tb.getX(), 0, Colour (0xff36d1ff), tb.getRight(), 0, false);
    grad.addColour (0.5, Colour (0xffb074ff));
    g.setGradientFill (grad);
    g.fillPath (titlePath);
    g.setGradientFill (juce::ColourGradient (Colour (0x00ffffff), tb.getX() + shift - 40.0f, 0, Colour (0x00ffffff), tb.getX() + shift + 40.0f, 0, false));
    {   // moving highlight band clipped to the letters
        juce::ColourGradient band (Colour (0x00ffffff), tb.getX() + shift - 50.0f, 0, Colour (0x00ffffff), tb.getX() + shift + 50.0f, 0, false);
        band.addColour (0.5, Colour (0x66ffffff));
        g.setGradientFill (band);
        g.fillPath (titlePath);
    }

    g.setColour (Colour (0xff8d8fb8));
    g.setFont (look::font (10.5f, true, 0.30f));
    g.drawText ("RANDOM MIDI GENERATOR", titleArea.getX() + 5, titleArea.getY() + 48, 320, 14, juce::Justification::centredLeft);

    // underline with a travelling spark
    const float ux0 = (float) titleArea.getX() + 5.0f, ux1 = ux0 + 300.0f, uy = (float) titleArea.getY() + 66.0f;
    g.setGradientFill (juce::ColourGradient (Colour (0x66ff4fd8), ux0, 0, Colour (0x0036d1ff), ux1, 0, false));
    g.fillRect (ux0, uy, ux1 - ux0, 1.2f);
    const float sx = ux0 + std::fmod (phase * 40.0f, ux1 - ux0);
    g.setGradientFill (juce::ColourGradient (Colour (0x00ffffff), sx - 24.0f, 0, Colour (0x00ffffff), sx + 24.0f, 0, false));
    juce::ColourGradient sp (Colour (0x00ffffff), sx - 24.0f, 0, Colour (0x00ffffff), sx + 24.0f, 0, false);
    sp.addColour (0.5, Colour (0xccffffff));
    g.setGradientFill (sp);
    g.fillRect (sx - 24.0f, uy - 0.5f, 48.0f, 2.2f);
}

void BeatForgeEditor::paint (Graphics& g)
{
    g.drawImageAt (background, 0, 0);
    paintHeader (g);

    // labels over the controls
    g.setColour (Colour (0xff8d8fb8));
    g.setFont (look::font (9.0f, true, 0.14f));
    g.drawText ("KEY", combos[0].box.getX(), combos[0].box.getY() - 15, 60, 12, juce::Justification::centredLeft);
    g.drawText ("SCALE", combos[1].box.getX(), combos[1].box.getY() - 15, 60, 12, juce::Justification::centredLeft);
    g.drawText ("LENGTH", combos[2].box.getX(), combos[2].box.getY() - 15, 60, 12, juce::Justification::centredLeft);

    // chord progression chips
    g.setColour (Colour (0xff8d8fb8));
    g.drawText ("HARMONY  (shared by every layer)", chipsArea.getX(), chipsArea.getY() + 4, 260, 12, juce::Justification::centredLeft);
    static const juce::uint32 chipCols[4] = { 0xffff4fd8, 0xffb074ff, 0xff36d1ff, 0xff4ff0b4 };
    for (int i = 0; i < chords.size() && i < 4; ++i)
    {
        Rectangle<float> chip ((float) chipsArea.getX() + (float) i * 70.0f, (float) chipsArea.getY() + 22.0f, 64.0f, 28.0f);
        const Colour c (chipCols[i]);
        look::glow (g, chip, 9.0f, c, 0.22f);
        g.setColour (Colour (0xe0120d2c)); g.fillRoundedRectangle (chip, 9.0f);
        g.setColour (c.withAlpha (0.85f)); g.drawRoundedRectangle (chip, 9.0f, 1.3f);
        g.setColour (Colour (0xffeef0ff));
        g.setFont (look::font (13.0f, true, 0.05f));
        g.drawText (chords[i], chip, juce::Justification::centred);
    }

    // section labels
    auto section = [&] (Rectangle<int> r, const juce::String& t)
    {
        g.setColour (Colour (0xffeef0ff));
        g.setFont (look::font (11.5f, true, 0.30f));
        g.drawText (t, r.getX(), r.getY(), 220, r.getHeight(), juce::Justification::centredLeft);
        juce::GlyphArrangement ga; ga.addLineOfText (look::font (11.5f, true, 0.30f), t, 0.0f, 0.0f);
        const float tw = ga.getBoundingBox (0, -1, true).getWidth() + 14.0f;
        g.setGradientFill (juce::ColourGradient (Colour (0x66b074ff), (float) r.getX() + tw, 0, Colour (0x00b074ff), (float) r.getRight(), 0, false));
        g.fillRect ((float) r.getX() + tw, (float) r.getCentreY() - 0.5f, (float) r.getWidth() - tw, 1.0f);
    };
    section (rhythmLabel, "RHYTHM");
    section (melodyLabel, "MELODY BRANCHES");

    // footer
    g.setColour (Colour (0xff8d8fb8));
    g.setFont (look::font (11.0f, false, 0.03f));
    g.drawText (status, footerArea.withTrimmedRight (250), juce::Justification::centredLeft);
    g.setColour (Colour (0xff4b4d75));
    g.drawText ("BEATFORGE v5  -  files go to Documents/BeatForge", footerArea, juce::Justification::centredRight);
}
