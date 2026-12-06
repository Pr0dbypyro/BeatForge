#include "PluginProcessor.h"
#include "PluginEditor.h"

//==============================================================================
juce::AudioProcessorValueTreeState::ParameterLayout BeatForgeProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;

    auto flt = [&] (const char* id, const char* name, float lo, float hi, float step, float def)
    {
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name,
                    NormalisableRange<float> (lo, hi, step), def));
    };

    StringArray styleNames;
    for (int i = 0; i < kNumStyles; ++i) styleNames.add (kStyles[i].name);
    StringArray scaleNames;
    for (int i = 0; i < 5; ++i) scaleNames.add (kScaleNames[i]);

    layout.add (std::make_unique<AudioParameterBool>   (ParameterID { "seqOn", 1 },    "Sequencer On", true));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "style", 1 },    "Style", styleNames, 0));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "bassPat", 1 },  "Bass Pattern",
                StringArray { "Style default", "Sustained root", "Octave bounce", "Offbeat", "Random" }, 0));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "key", 1 },      "Key",
                StringArray { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" }, 5));
    layout.add (std::make_unique<AudioParameterInt>    (ParameterID { "seed", 1 },     "Seed", 1, 999, 1));
    flt ("swing", "Swing (-1 = style default)", -1.0f, 0.4f, 0.01f, -1.0f);
    flt ("human", "Humanize", 0.0f, 1.0f, 0.01f, 0.5f);

    flt ("kickLvl",  "Kick Level",        0.0f, 1.5f, 0.01f, 1.0f);
    flt ("snareLvl", "Snare/Clap Level",  0.0f, 1.5f, 0.01f, 0.9f);
    flt ("hatLvl",   "Hat Level",         0.0f, 1.5f, 0.01f, 0.7f);
    flt ("bassLvl",  "808 Level",         0.0f, 1.5f, 0.01f, 0.9f);
    flt ("master",   "Master",            0.0f, 1.0f, 0.01f, 0.75f);

    layout.add (std::make_unique<AudioParameterBool>   (ParameterID { "chordsOn", 1 }, "Chords On", true));
    layout.add (std::make_unique<AudioParameterBool>   (ParameterID { "melodyOn", 1 }, "Melody On", true));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "scale", 1 },    "Scale", scaleNames, 0));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "chordRhy", 1 }, "Chord Rhythm",
                StringArray { "Sustained", "Stabs", "Arpeggio" }, 0));
    layout.add (std::make_unique<AudioParameterInt>    (ParameterID { "chordOct", 1 }, "Chord Octave", -2, 2, 0));
    layout.add (std::make_unique<AudioParameterInt>    (ParameterID { "melOct", 1 },   "Melody Octave", -2, 2, 0));
    flt ("melDens",  "Melody Density", 0.1f, 1.0f, 0.01f, 0.5f);
    flt ("chordLvl", "Chord Level",    0.0f, 1.5f, 0.01f, 0.7f);
    flt ("melLvl",   "Melody Level",   0.0f, 1.5f, 0.01f, 0.6f);

    layout.add (std::make_unique<AudioParameterBool>   (ParameterID { "freeRun", 1 },  "Free Run (ignore host transport)", false));
    flt ("bpm", "Free-Run BPM", 60.0f, 200.0f, 1.0f, 140.0f);

    // ---- MIDI generator mode (v3) ----
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "midiOut", 1 }, "MIDI Out",
                StringArray { "Off", "All layers", "Drums only", "808 only", "Chords only", "Melody only" }, 1));
    layout.add (std::make_unique<AudioParameterBool>   (ParameterID { "sound", 1 }, "Internal Sound", true));

    // ---- sound shaping (new in v2) ----
    flt ("kickTune",  "Kick Tune (Hz)",  35.0f, 70.0f, 1.0f, 48.0f);
    flt ("kickDecay", "Kick Decay",      0.10f, 0.60f, 0.01f, 0.28f);
    flt ("bassDrive", "808 Drive",       1.0f, 6.0f, 0.05f, 2.5f);
    flt ("tone",      "Pad/Lead Tone",   0.0f, 1.0f, 0.01f, 0.55f);
    flt ("pump",      "Sidechain Pump",  0.0f, 1.0f, 0.01f, 0.4f);
    flt ("reverb",    "Reverb",          0.0f, 1.0f, 0.01f, 0.2f);
    flt ("delay",     "Delay",           0.0f, 1.0f, 0.01f, 0.15f);
    flt ("drive",     "Master Drive",    1.0f, 3.0f, 0.01f, 1.2f);
    return layout;
}

BeatForgeProcessor::BeatForgeProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    for (auto& c : customPat) c.store ('.');
}

void BeatForgeProcessor::prepareToPlay (double sr, int)
{
    sampleRate = sr;
    voices.prepare (sr);
    ducker.prepare (sr);
    delay.prepare (sr);

    SynthConfig pad;                       // soft, wide, slightly detuned pad
    pad.attack = 0.025f; pad.release = 0.18f; pad.detune = 0.004f;
    pad.h2 = 0.4f; pad.h3 = 0.2f; pad.h4 = 0.1f; pad.amp = 0.12f;
    chords.prepare (sr, pad);

    SynthConfig ld;                        // brighter lead with gentle vibrato
    ld.attack = 0.006f; ld.release = 0.09f; ld.detune = 0.002f;
    ld.h2 = 0.5f; ld.h3 = 0.35f; ld.h4 = 0.25f; ld.amp = 0.2f;
    ld.vibDepth = 0.003f; ld.vibRate = 5.5f; ld.vibDelay = 0.15f;
    lead.prepare (sr, ld);

    reverb.setSampleRate (sr);
    juce::Reverb::Parameters rp;
    rp.roomSize = 0.7f; rp.damping = 0.45f; rp.wetLevel = 0.45f; rp.dryLevel = 0.0f;
    rp.width = 1.0f; rp.freezeMode = 0.0f;
    reverb.setParameters (rp);
    reverb.reset();

    const Settings s = readSettings();
    const float init[S_COUNT] = { s.kickLvl, s.snareLvl, s.hatLvl, s.bassLvl, s.chordLvl, s.melLvl,
                                  s.master, s.drive, s.reverbMix, s.delayMix, s.pump };
    for (int i = 0; i < S_COUNT; ++i)
    {
        sm[i].reset (sr, 0.03);
        sm[i].setCurrentAndTargetValue (init[i]);
    }

    wasRunning = false;
    freePos = 0.0;
    midiOut.ensureSize (16384);
    midiOut.clear();
    nPend = 0; nextDue = INT64_MAX; sampleClock = 0;
}

bool BeatForgeProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo()
        || layouts.getMainOutputChannelSet() == juce::AudioChannelSet::mono();
}

BeatForgeProcessor::Settings BeatForgeProcessor::readSettings() const
{
    Settings s;
    s.eng.style       = juce::jlimit (0, kNumStyles - 1, (int) param ("style"));
    s.eng.bassPattern = (int) param ("bassPat");
    s.eng.key         = (int) param ("key");
    s.eng.scale       = juce::jlimit (0, 4, (int) param ("scale"));
    s.eng.chordRhythm = (int) param ("chordRhy");
    s.eng.chordOct    = (int) param ("chordOct");
    s.eng.melOct      = (int) param ("melOct");
    s.eng.seed        = (uint32_t) param ("seed");
    s.eng.humanize    = param ("human");
    s.eng.melDensity  = param ("melDens");
    s.eng.chordsOn    = param ("chordsOn") > 0.5f;
    s.eng.melodyOn    = param ("melodyOn") > 0.5f;

    const float sw = param ("swing");
    s.swing     = sw < 0.0f ? kStyles[s.eng.style].swing : sw;
    s.kickLvl   = param ("kickLvl");   s.snareLvl = param ("snareLvl");
    s.hatLvl    = param ("hatLvl");    s.bassLvl  = param ("bassLvl");
    s.chordLvl  = param ("chordLvl");  s.melLvl   = param ("melLvl");
    s.master    = param ("master");    s.drive    = param ("drive");
    s.kickTune  = param ("kickTune");  s.kickDecay = param ("kickDecay");
    s.bassDrive = param ("bassDrive"); s.tone     = param ("tone");
    s.pump      = param ("pump");      s.reverbMix = param ("reverb");
    s.delayMix  = param ("delay");
    s.bpm       = (double) param ("bpm");
    s.seqOn     = param ("seqOn") > 0.5f;
    s.freeRun   = param ("freeRun") > 0.5f;
    s.midiOut   = (int) param ("midiOut");
    s.soundOn   = param ("sound") > 0.5f;
    return s;
}

//==============================================================================
// Editable drum grid
char BeatForgeProcessor::getCell (int row, int col) const
{
    if (customActive.load() != 0) return customPat[(size_t) (row * 16 + col)].load();
    const StyleDef& st = kStyles[juce::jlimit (0, kNumStyles - 1, (int) param ("style"))];
    const char* r = row == 0 ? st.kick : row == 1 ? st.snare : row == 2 ? st.clap : row == 3 ? st.hat : st.open;
    return r[col];
}

void BeatForgeProcessor::editCell (int row, int col)
{
    if (row < 0 || row > 4 || col < 0 || col > 15) return;

    if (customActive.load() == 0)                       // first edit: start from the current style
    {
        for (int r = 0; r < 5; ++r)
            for (int c = 0; c < 16; ++c)
                customPat[(size_t) (r * 16 + c)].store (getCell (r, c));
        customActive.store (1);
    }

    auto& cell = customPat[(size_t) (row * 16 + col)];
    const char cur = cell.load();
    if (row == 3)   cell.store (cur == '.' ? 'x' : cur == 'x' ? 'o' : '.');    // hats: off -> hit -> soft
    else            cell.store (cur == 'x' ? '.' : 'x');
}

//==============================================================================
void BeatForgeProcessor::emitNote (int ch, int note, float vel, double lenSamples, int at)
{
    for (int i = 0; i < nPend; ++i)                     // end an identical note that is still sounding
        if (pend[i].ch == ch && pend[i].note == note)
        {
            midiOut.addEvent (juce::MidiMessage::noteOff (ch, note), at);
            pend[i] = pend[--nPend];
            break;
        }

    midiOut.addEvent (juce::MidiMessage::noteOn (ch, note, (juce::uint8) juce::jlimit (1, 127, (int) std::lround (vel * 127.0f))), at);

    if (nPend < 256)
    {
        const int64_t due = sampleClock + (int64_t) std::max (1.0, lenSamples);
        pend[nPend++] = { due, ch, note };
        nextDue = std::min (nextDue, due);
    }
    else
        midiOut.addEvent (juce::MidiMessage::noteOff (ch, note), at);      // table full: never leave a note hanging
}

void BeatForgeProcessor::flushPending (int at)
{
    for (int i = 0; i < nPend; ++i)
        midiOut.addEvent (juce::MidiMessage::noteOff (pend[i].ch, pend[i].note), at);
    nPend = 0;
    nextDue = INT64_MAX;
}

void BeatForgeProcessor::fireStep (int64_t g, const Settings& s, const char* custom, int sampleInBlock)
{
    NoteEvent ev[48];
    const int n = generateStep (g, s.eng, custom, ev, 48);
    displayStep.store ((int) (((g % 16) + 16) % 16));

    const float stepSec = (float) stepSeconds;
    const double stepSamples = stepSeconds * sampleRate;
    for (int k = 0; k < n; ++k)
    {
        const NoteEvent& e = ev[k];

        // ---- MIDI out: all layers on channels 10/1/2/3, or one layer on its own ----
        if (s.midiOut != 0 && (s.midiOut == 1 || e.layer == s.midiOut - 2))
        {
            int ch = 1;
            if (e.layer == LayerDrum) ch = 10;
            else if (s.midiOut == 1) ch = (e.layer == LayerBass) ? 1 : (e.layer == LayerChord) ? 2 : 3;

            const double len = e.layer == LayerDrum ? stepSamples * 0.5
                                                    : std::max (0.002 * sampleRate, (double) e.lengthSteps * stepSamples * 0.98);
            emitNote (ch, e.note, e.vel, len, sampleInBlock);
        }

        switch (e.layer)
        {
            case LayerDrum:
                switch (e.note)
                {
                    case NoteKick:  voices.triggerKick (e.vel); ducker.trigger(); break;
                    case NoteSnare: voices.triggerSnare (e.vel); break;
                    case NoteClap:  voices.triggerClap (e.vel);  break;
                    case NoteHat:   voices.triggerHat (e.vel);   break;
                    case NoteOpen:  voices.triggerOpen (e.vel);  break;
                    default: break;
                }
                break;
            case LayerBass:
                voices.triggerBass (midiToHz (e.note), (float) e.lengthSteps * stepSec, e.vel, e.slide);
                break;
            case LayerChord:
                chords.trigger (midiToHz (e.note), (float) e.lengthSteps * stepSec - 0.01f, e.vel);
                break;
            case LayerLead:
                lead.trigger (midiToHz (e.note), (float) e.lengthSteps * stepSec, e.vel);
                break;
            default: break;
        }
    }
}

void BeatForgeProcessor::handleMidi (const juce::MidiMessage& m)
{
    if (! m.isNoteOn()) return;
    const float v = m.getFloatVelocity();
    switch (m.getNoteNumber())
    {
        case NoteKick:  voices.triggerKick (v); ducker.trigger(); break;
        case NoteSnare: voices.triggerSnare (v); break;
        case NoteClap:  voices.triggerClap (v);  break;
        case NoteHat:   voices.triggerHat (v);   break;
        case NoteOpen:  voices.triggerOpen (v);  break;
        default:        voices.triggerBass (midiToHz (m.getNoteNumber()), 0.5f, v, false); break;
    }
}

//==============================================================================
void BeatForgeProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    buffer.clear();
    midiOut.clear();

    Settings s = readSettings();

    // choosing a different style throws away the hand-edited grid
    if (s.eng.style != lastStyle)
    {
        if (lastStyle >= 0) customActive.store (0);
        lastStyle = s.eng.style;
    }

    // ---- transport ----
    bool hostPlaying = false, hostHasPpq = false;
    double hostPpq = 0.0;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            hostPlaying = pos->getIsPlaying();
            if (auto p = pos->getPpqPosition()) { hostPpq = *p; hostHasPpq = true; }
            if (auto b = pos->getBpm())
            {
                lastHostBpm.store (*b);
                if (! s.freeRun) s.bpm = *b;
            }
        }
    s.bpm = juce::jlimit (30.0, 300.0, s.bpm);
    stepSeconds = 60.0 / s.bpm / 4.0;

    const bool running = s.seqOn && (s.freeRun || (hostPlaying && hostHasPpq));
    const double inc = s.bpm / 60.0 * 4.0 / sampleRate;          // steps per sample
    double pos = s.freeRun ? freePos : hostPpq * 4.0;

    if (running && (! wasRunning || std::abs (pos - expectedPos) > 0.5))
        nextStep = (int64_t) std::ceil (pos - 1.0e-6);           // transport started or jumped

    // stopping playback (or switching MIDI out off) releases every note that is still held
    if ((wasRunning && ! running) || (s.midiOut == 0 && nPend > 0))
        flushPending (0);

    // ---- per-block parameter setup ----
    voices.setKick (s.kickTune, s.kickDecay);
    voices.setBassDrive (s.bassDrive);
    const float toneHz = 300.0f * std::pow (2.0f, 5.5f * param ("tone"));
    chords.setCutoff (toneHz);
    lead.setCutoff (toneHz * 2.0f);

    const float targets[S_COUNT] = { s.kickLvl, s.snareLvl, s.hatLvl, s.bassLvl, s.chordLvl, s.melLvl,
                                     s.master, s.drive, s.reverbMix, s.delayMix, s.pump };
    for (int i = 0; i < S_COUNT; ++i) sm[i].setTargetValue (targets[i]);

    char customBuf[80];
    const char* customPtr = nullptr;
    if (customActive.load() != 0)
    {
        for (int i = 0; i < 80; ++i) customBuf[i] = customPat[(size_t) i].load();
        customPtr = customBuf;
    }

    const int delaySamples = (int) (0.75 * 60.0 / s.bpm * sampleRate);   // dotted eighth

    auto midiIt = midi.begin();
    float* left  = buffer.getWritePointer (0);
    float* right = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : nullptr;

    for (int start = 0; start < numSamples; start += kChunk)
    {
        const int len = std::min (kChunk, numSamples - start);

        for (int k = 0; k < len; ++k)
        {
            const int n = start + k;

            if (nPend > 0 && sampleClock >= nextDue)            // note-offs that are due
            {
                int64_t nd = INT64_MAX;
                for (int i = 0; i < nPend;)
                {
                    if (pend[i].at <= sampleClock) { midiOut.addEvent (juce::MidiMessage::noteOff (pend[i].ch, pend[i].note), n); pend[i] = pend[--nPend]; }
                    else { nd = std::min (nd, pend[i].at); ++i; }
                }
                nextDue = nd;
            }

            while (midiIt != midi.end() && (*midiIt).samplePosition <= n)
            {
                handleMidi ((*midiIt).getMessage());
                ++midiIt;
            }

            if (running)
            {
                for (;;)
                {
                    const double swingOffset = (nextStep & 1) ? (double) s.swing * 0.5 : 0.0;
                    if (pos < (double) nextStep + swingOffset) break;
                    fireStep (nextStep, s, customPtr, n);
                    ++nextStep;
                }
                pos += inc;
            }

            ++sampleClock;

            // ---- voices ----
            const DrumFrame f = voices.process();
            const StereoSample c = chords.process();
            const StereoSample l = lead.process();

            const float kL = sm[S_KICK].getNextValue(),  sL = sm[S_SNARE].getNextValue();
            const float hL = sm[S_HAT].getNextValue(),   bL = sm[S_BASS].getNextValue();
            const float cL = sm[S_CHORD].getNextValue(), lL = sm[S_LEAD].getNextValue();
            const float rM = sm[S_REVERB].getNextValue(), dM = sm[S_DELAY].getNextValue();
            const float pump = sm[S_PUMP].getNextValue();
            revGain[k] = rM;

            const float gd = ducker.next (pump);                 // duck depth for harmony
            const float gb = 1.0f - (1.0f - gd) * 0.6f;          // bass ducks less

            const float cl = c.l * cL * gd, cr = c.r * cL * gd;
            const float ll = l.l * lL * gd, lr = l.r * lL * gd;
            const float kick = f.kick * kL, snare = f.snare * sL, hat = f.hat * hL, bass = f.bass * bL * gb;

            float dl = 0.0f, dr = 0.0f;
            delay.process (ll * 0.6f + cl * 0.15f, lr * 0.6f + cr * 0.15f, delaySamples, 0.42f, dl, dr);

            // drums sit in the middle, hats lean a little right
            dryL[k] = kick + snare + hat * 0.75f + bass + cl + ll + dl * dM;
            dryR[k] = kick + snare + hat * 1.00f + bass + cr + lr + dr * dM;

            revL[k] = cl * 0.45f + ll * 0.7f + snare * 0.5f + hat * 0.1f;
            revR[k] = cr * 0.45f + lr * 0.7f + snare * 0.5f + hat * 0.1f;
        }

        reverb.processStereo (revL, revR, len);

        for (int k = 0; k < len; ++k)
        {
            const float rMix = revGain[k];
            const float master = sm[S_MASTER].getNextValue();
            const float drive  = sm[S_DRIVE].getNextValue();
            const float comp = 1.0f / std::sqrt (drive);

            soundGain += ((s.soundOn ? 1.0f : 0.0f) - soundGain) * 0.003f;
            const float outL = std::tanh ((dryL[k] + revL[k] * rMix) * drive) * master * comp * soundGain;
            const float outR = std::tanh ((dryR[k] + revR[k] * rMix) * drive) * master * comp * soundGain;
            left[start + k] = outL;
            if (right != nullptr) right[start + k] = outR;
        }
    }

    if (s.freeRun && running) freePos = pos;
    expectedPos = pos;
    wasRunning = running;
    isRunning.store (running);

    if (s.midiOut != 0 || midiOut.getNumEvents() > 0)
        midi.swapWith (midiOut);
}

//==============================================================================
// Writes the current pattern as a multi-track MIDI file you can drag into FL Studio.
bool BeatForgeProcessor::writeMidiFile (const juce::File& dest, int bars)
{
    const Settings s = readSettings();
    const double bpm = juce::jlimit (30.0, 300.0, s.freeRun ? s.bpm : lastHostBpm.load());

    char customBuf[80];
    const char* customPtr = nullptr;
    if (customActive.load() != 0)
    {
        for (int i = 0; i < 80; ++i) customBuf[i] = customPat[(size_t) i].load();
        customPtr = customBuf;
    }

    juce::MidiMessageSequence meta, drums, bass, chordSeq, leadSeq;
    meta.addEvent (juce::MidiMessage::tempoMetaEvent ((int) (60000000.0 / bpm)));
    meta.addEvent (juce::MidiMessage::timeSignatureMetaEvent (4, 4));
    drums.addEvent    (juce::MidiMessage::textMetaEvent (3, "BeatForge Drums"));
    bass.addEvent     (juce::MidiMessage::textMetaEvent (3, "BeatForge 808"));
    chordSeq.addEvent (juce::MidiMessage::textMetaEvent (3, "BeatForge Chords"));
    leadSeq.addEvent  (juce::MidiMessage::textMetaEvent (3, "BeatForge Melody"));

    const double stepTicks = 240.0;                     // 960 ticks per quarter note
    NoteEvent ev[48];

    for (int64_t g = 0; g < (int64_t) bars * 16; ++g)
    {
        const int n = generateStep (g, s.eng, customPtr, ev, 48);
        double t = (double) g * stepTicks;
        if (g & 1) t += (double) s.swing * 0.5 * stepTicks;

        for (int k = 0; k < n; ++k)
        {
            const NoteEvent& e = ev[k];
            const juce::uint8 v = (juce::uint8) juce::jlimit (1, 127, (int) std::lround (e.vel * 127.0f));
            const double lenTicks = e.layer == LayerDrum ? 100.0
                                  : std::max (30.0, (double) e.lengthSteps * stepTicks - 8.0);

            juce::MidiMessageSequence* seq = &drums;
            int channel = 10;
            if (e.layer == LayerBass)  { seq = &bass;     channel = 1; }
            if (e.layer == LayerChord) { seq = &chordSeq; channel = 2; }
            if (e.layer == LayerLead)  { seq = &leadSeq;  channel = 3; }

            auto on = juce::MidiMessage::noteOn (channel, e.note, v);
            on.setTimeStamp (t);
            auto off = juce::MidiMessage::noteOff (channel, e.note);
            off.setTimeStamp (t + lenTicks);
            seq->addEvent (on);
            seq->addEvent (off);
        }
    }

    juce::MidiFile mf;
    mf.setTicksPerQuarterNote (960);
    for (auto* seq : { &meta, &drums, &bass, &chordSeq, &leadSeq })
    {
        seq->updateMatchedPairs();
        mf.addTrack (*seq);
    }

    dest.deleteFile();
    if (auto os = dest.createOutputStream())
        return mf.writeTo (*os);
    return false;
}

//==============================================================================
juce::AudioProcessorEditor* BeatForgeProcessor::createEditor()
{
    return new BeatForgeEditor (*this);
}

void BeatForgeProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    juce::String pat;
    for (auto& c : customPat) pat += juce::String::charToString ((juce::juce_wchar) c.load());
    apvts.state.setProperty ("customActive", customActive.load(), nullptr);
    apvts.state.setProperty ("customPat", pat, nullptr);

    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void BeatForgeProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
            const juce::String pat = apvts.state.getProperty ("customPat", "").toString();
            if (pat.length() == 80)
            {
                for (int i = 0; i < 80; ++i) customPat[(size_t) i].store ((char) pat[i]);
                customActive.store ((int) apvts.state.getProperty ("customActive", 0));
                lastStyle = -1;      // don't treat the restored style as a style change
            }
        }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new BeatForgeProcessor();
}
