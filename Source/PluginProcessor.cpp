#include "PluginProcessor.h"
#include "PluginEditor.h"

//==============================================================================
juce::AudioProcessorValueTreeState::ParameterLayout BeatForgeProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;

    StringArray styleNames;
    for (int i = 0; i < kNumStyles; ++i) styleNames.add (kStyles[i].name);

    layout.add (std::make_unique<AudioParameterBool>   (ParameterID { "seqOn", 1 },   "Sequencer On", true));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "style", 1 },   "Style", styleNames, 0));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "bassPat", 1 }, "Bass Pattern",
                StringArray { "Style default", "Sustained root", "Octave bounce", "Offbeat", "Random" }, 0));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "key", 1 },     "Key",
                StringArray { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" }, 5));
    layout.add (std::make_unique<AudioParameterInt>    (ParameterID { "seed", 1 },    "Seed", 1, 999, 1));
    layout.add (std::make_unique<AudioParameterFloat>  (ParameterID { "swing", 1 },   "Swing (-1 = style default)",
                NormalisableRange<float> (-1.0f, 0.4f, 0.01f), -1.0f));
    layout.add (std::make_unique<AudioParameterFloat>  (ParameterID { "human", 1 },   "Humanize",
                NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.5f));

    layout.add (std::make_unique<AudioParameterFloat>  (ParameterID { "kickLvl", 1 },  "Kick Level",
                NormalisableRange<float> (0.0f, 1.5f, 0.01f), 1.0f));
    layout.add (std::make_unique<AudioParameterFloat>  (ParameterID { "snareLvl", 1 }, "Snare/Clap Level",
                NormalisableRange<float> (0.0f, 1.5f, 0.01f), 1.0f));
    layout.add (std::make_unique<AudioParameterFloat>  (ParameterID { "hatLvl", 1 },   "Hat Level",
                NormalisableRange<float> (0.0f, 1.5f, 0.01f), 1.0f));
    layout.add (std::make_unique<AudioParameterFloat>  (ParameterID { "bassLvl", 1 },  "808 Level",
                NormalisableRange<float> (0.0f, 1.5f, 0.01f), 1.0f));
    layout.add (std::make_unique<AudioParameterFloat>  (ParameterID { "master", 1 },   "Master",
                NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.8f));

    layout.add (std::make_unique<AudioParameterBool>   (ParameterID { "chordsOn", 1 }, "Chords On", true));
    layout.add (std::make_unique<AudioParameterBool>   (ParameterID { "melodyOn", 1 }, "Melody On", true));
    StringArray scaleNames;
    for (int i = 0; i < 5; ++i) scaleNames.add (kScaleNames[i]);
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "scale", 1 },    "Scale", scaleNames, 0));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "chordRhy", 1 }, "Chord Rhythm",
                StringArray { "Sustained", "Stabs", "Arpeggio" }, 0));
    layout.add (std::make_unique<AudioParameterInt>    (ParameterID { "chordOct", 1 }, "Chord Octave", -2, 2, 0));
    layout.add (std::make_unique<AudioParameterInt>    (ParameterID { "melOct", 1 },   "Melody Octave", -2, 2, 0));
    layout.add (std::make_unique<AudioParameterFloat>  (ParameterID { "melDens", 1 },  "Melody Density",
                NormalisableRange<float> (0.1f, 1.0f, 0.01f), 0.5f));
    layout.add (std::make_unique<AudioParameterFloat>  (ParameterID { "chordLvl", 1 }, "Chord Level",
                NormalisableRange<float> (0.0f, 1.5f, 0.01f), 0.8f));
    layout.add (std::make_unique<AudioParameterFloat>  (ParameterID { "melLvl", 1 },   "Melody Level",
                NormalisableRange<float> (0.0f, 1.5f, 0.01f), 0.8f));

    layout.add (std::make_unique<AudioParameterBool>   (ParameterID { "freeRun", 1 }, "Free Run (ignore host transport)", false));
    layout.add (std::make_unique<AudioParameterFloat>  (ParameterID { "bpm", 1 },     "Free-Run BPM",
                NormalisableRange<float> (60.0f, 200.0f, 1.0f), 140.0f));
    return layout;
}

BeatForgeProcessor::BeatForgeProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
}

void BeatForgeProcessor::prepareToPlay (double sr, int)
{
    sampleRate = sr;
    voices.prepare (sr);

    SynthConfig pad;                       // soft, slightly detuned chord pad
    pad.attack = 0.02f; pad.release = 0.15f; pad.detune = 0.004f;
    pad.h2 = 0.4f; pad.h3 = 0.2f; pad.h4 = 0.1f; pad.amp = 0.12f;
    chords.prepare (sr, pad);

    SynthConfig ld;                        // brighter, quicker lead
    ld.attack = 0.005f; ld.release = 0.08f; ld.detune = 0.002f;
    ld.h2 = 0.5f; ld.h3 = 0.35f; ld.h4 = 0.25f; ld.amp = 0.22f;
    lead.prepare (sr, ld);
    wasRunning = false;
    freePos = 0.0;
}

bool BeatForgeProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo()
        || layouts.getMainOutputChannelSet() == juce::AudioChannelSet::mono();
}

BeatForgeProcessor::Settings BeatForgeProcessor::readSettings() const
{
    Settings s;
    s.style       = juce::jlimit (0, kNumStyles - 1, (int) param ("style"));
    s.bassPattern = (int) param ("bassPat");
    s.key         = (int) param ("key");
    s.seed        = (uint32_t) param ("seed");
    const float sw = param ("swing");
    s.swing       = sw < 0.0f ? kStyles[s.style].swing : sw;
    s.humanize    = param ("human");
    s.kickLvl     = param ("kickLvl");
    s.snareLvl    = param ("snareLvl");
    s.hatLvl      = param ("hatLvl");
    s.bassLvl     = param ("bassLvl");
    s.master      = param ("master");
    s.bpm         = (double) param ("bpm");
    s.scale       = juce::jlimit (0, 4, (int) param ("scale"));
    s.chordRhythm = (int) param ("chordRhy");
    s.chordOct    = (int) param ("chordOct");
    s.melOct      = (int) param ("melOct");
    s.melDensity  = param ("melDens");
    s.chordLvl    = param ("chordLvl");
    s.melLvl      = param ("melLvl");
    s.chordsOn    = param ("chordsOn") > 0.5f;
    s.melodyOn    = param ("melodyOn") > 0.5f;
    s.seqOn       = param ("seqOn") > 0.5f;
    s.freeRun     = param ("freeRun") > 0.5f;
    return s;
}

//==============================================================================
void BeatForgeProcessor::triggerStep (int64_t g, const Settings& s)
{
    const StyleDef& st = kStyles[s.style];
    const int i = (int) (((g % 16) + 16) % 16);
    const int64_t bar = (g - i) / 16;
    const bool endOfPhrase = (((bar % 4) + 4) % 4) == 3;
    const float h = s.humanize;
    const float sv = st.vel;

    displayStep.store (i);

    auto vel = [&] (uint32_t inst, float base)
    {
        float r = hash01 (s.seed, g, inst);
        return base * (1.0f + (r - 0.5f) * 0.24f * h * 2.0f) * sv;
    };

    // Kick (with the odd ghost kick for groove)
    if (st.kick[i] == 'x')
        voices.triggerKick (vel (0, 1.0f) * s.kickLvl);
    else if (hash01 (s.seed, g, 10) < 0.04f * h)
        voices.triggerKick (vel (1, 0.5f) * s.kickLvl);

    // Snare + clap
    if (st.snare[i] == 'x') voices.triggerSnare (vel (2, 0.9f) * s.snareLvl);
    if (st.clap[i]  == 'x') voices.triggerClap  (vel (3, 0.7f) * s.snareLvl);

    // Hats, with a build-up at the end of each 4-bar phrase
    char hc = st.hat[i];
    float hatVel = (hc == 'x') ? 0.85f : (hc == 'o') ? 0.55f : 0.0f;
    if (endOfPhrase && st.roll && i >= 12)
        hatVel = 0.4f + 0.1f * (float) (i - 12);
    if (hatVel > 0.0f) voices.triggerHat (vel (4, hatVel) * s.hatLvl);
    if (st.open[i] == 'x') voices.triggerOpen (vel (5, 0.8f) * s.hatLvl);

    // Snare fill for styles without a hat roll
    if (endOfPhrase && ! st.roll && i >= 13 && hash01 (s.seed, bar, 20) < 0.7f)
        voices.triggerSnare (vel (6, 0.6f) * s.snareLvl);

    // Chords
    const float stepSecondsHarm = (float) (60.0 / s.bpm / 4.0);
    const int* scale = kScales[s.scale];
    if (s.chordsOn)
    {
        const int root = st.prog[(int) (((bar % 4) + 4) % 4)];
        const int degs[4] = { root, root + 2, root + 4, root + 6 };
        const int nd = st.sevenths ? 4 : 3;
        const int base = 48 + s.key + 12 * s.chordOct;

        if (s.chordRhythm == 0)
        {
            if (i == 0)
                for (int k = 0; k < nd; ++k)
                    chords.trigger (midiToHz (degreeToNote (scale, base, degs[k])),
                                    16.0f * stepSecondsHarm - 0.01f, vel (8 + (uint32_t) k, 0.7f) * s.chordLvl);
        }
        else if (s.chordRhythm == 1)
        {
            const bool stab = (i == 0) || ((i == 3 || i == 6 || i == 10 || i == 12) && hash01 (s.seed, g, 30) < 0.8f);
            if (stab)
                for (int k = 0; k < nd; ++k)
                    chords.trigger (midiToHz (degreeToNote (scale, base, degs[k])),
                                    2.0f * stepSecondsHarm, vel (8 + (uint32_t) k, 0.7f) * s.chordLvl);
        }
        else
        {
            const int note = degreeToNote (scale, base, degs[i % nd]) + (((i / 4) % 2) ? 12 : 0);
            chords.trigger (midiToHz (note), stepSecondsHarm, vel (12, 0.65f) * s.chordLvl);
        }
    }

    // Melody
    if (s.melodyOn)
    {
        const MelodyBar mb = makeMelodyBar (st, s.seed, bar, s.melDensity);
        if (mb.hit[i])
        {
            const int melBase = 60 + s.key - (s.key > 6 ? 12 : 0) + 12 * s.melOct;
            lead.trigger (midiToHz (degreeToNote (scale, melBase, mb.deg[i])),
                          (float) mb.len[i] * stepSecondsHarm, vel (13, 0.8f) * s.melLvl);
        }
    }

    // 808 bass
    const BassPattern bp = makeBassPattern (s.bassPattern, st, s.seed, bar);
    const float stepSeconds = (float) (60.0 / s.bpm / 4.0);
    const int rootMidi = 24 + s.key;
    for (int k = 0; k < bp.count; ++k)
        if (bp.n[k].step == i)
        {
            float freq = 440.0f * std::pow (2.0f, ((float) (rootMidi + bp.n[k].semitones) - 69.0f) / 12.0f);
            voices.triggerBass (freq, (float) bp.n[k].length * stepSeconds, 0.9f * s.bassLvl);
        }
}

void BeatForgeProcessor::handleMidi (const juce::MidiMessage& m, const Settings& s)
{
    if (! m.isNoteOn()) return;
    const float v = m.getFloatVelocity();
    switch (m.getNoteNumber())
    {
        case 36: voices.triggerKick  (v * s.kickLvl);  break;
        case 38: voices.triggerSnare (v * s.snareLvl); break;
        case 39: voices.triggerClap  (v * s.snareLvl); break;
        case 42: voices.triggerHat   (v * s.hatLvl);   break;
        case 46: voices.triggerOpen  (v * s.hatLvl);   break;
        default:
        {
            float freq = 440.0f * std::pow (2.0f, ((float) m.getNoteNumber() - 69.0f) / 12.0f);
            voices.triggerBass (freq, 0.5f, v * s.bassLvl);
            break;
        }
    }
}

//==============================================================================
void BeatForgeProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    buffer.clear();

    Settings s = readSettings();

    // ---- transport ----
    bool hostPlaying = false;
    double hostPpq = 0.0;
    bool hostHasPpq = false;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            hostPlaying = pos->getIsPlaying();
            if (auto p = pos->getPpqPosition()) { hostPpq = *p; hostHasPpq = true; }
            if (auto b = pos->getBpm())          { if (! s.freeRun) s.bpm = *b; }
        }

    const bool running = s.seqOn && (s.freeRun || (hostPlaying && hostHasPpq));
    const double inc = s.bpm / 60.0 * 4.0 / sampleRate;       // steps per sample
    double pos = s.freeRun ? freePos : hostPpq * 4.0;

    if (running)
    {
        if (! wasRunning || std::abs (pos - expectedPos) > 0.5)
            nextStep = (int64_t) std::ceil (pos - 1.0e-6);     // transport started or jumped
    }

    auto midiIt = midi.begin();

    float* left  = buffer.getWritePointer (0);
    float* right = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : nullptr;

    for (int n = 0; n < numSamples; ++n)
    {
        while (midiIt != midi.end() && (*midiIt).samplePosition <= n)
        {
            handleMidi ((*midiIt).getMessage(), s);
            ++midiIt;
        }

        if (running)
        {
            for (;;)
            {
                const double swingOffset = (nextStep & 1) ? (double) s.swing * 0.5 : 0.0;
                if (pos < (double) nextStep + swingOffset) break;
                triggerStep (nextStep, s);
                ++nextStep;
            }
            pos += inc;
        }

        // soft clip so stacked hits never harshly clip
        const float out = std::tanh ((voices.process() + chords.process() + lead.process()) * 0.9f) * s.master;
        left[n] = out;
        if (right != nullptr) right[n] = out;
    }

    if (s.freeRun && running) freePos = pos;
    expectedPos = pos;
    wasRunning = running;
    isRunning.store (running);
}

//==============================================================================
juce::AudioProcessorEditor* BeatForgeProcessor::createEditor()
{
    return new BeatForgeEditor (*this);
}

void BeatForgeProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void BeatForgeProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new BeatForgeProcessor();
}
