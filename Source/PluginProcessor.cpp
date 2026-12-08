#include "PluginProcessor.h"
#include "PluginEditor.h"

//==============================================================================
juce::AudioProcessorValueTreeState::ParameterLayout BeatForgeProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;

    StringArray scaleNames;
    for (int i = 0; i < gen::kNumScales; ++i) scaleNames.add (gen::scaleDef (i).name);

    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "key", 1 },   "Key",
                StringArray { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" }, 5));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "scale", 1 }, "Scale", scaleNames, 0));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "bars", 1 },  "Length",
                StringArray { "1 bar", "2 bars", "4 bars", "8 bars", "16 bars" }, 2));
    layout.add (std::make_unique<AudioParameterFloat>  (ParameterID { "bpm", 1 },   "Tempo (used if FL gives none)",
                NormalisableRange<float> (60.0f, 200.0f, 1.0f), 140.0f));

    for (int i = 0; i < gen::NumLayers; ++i)
    {
        const String id (kLayers[i].id), nm (kLayers[i].name);
        layout.add (std::make_unique<AudioParameterBool>  (ParameterID { id + "On", 1 },   nm + " included", true));
        layout.add (std::make_unique<AudioParameterBool>  (ParameterID { id + "Lock", 1 }, nm + " locked", false));
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { id + "Dens", 1 }, nm + " density",
                    NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.5f));
    }
    return layout;
}

uint32_t BeatForgeProcessor::randomSeed()
{
    return (uint32_t) (1 + juce::Random::getSystemRandom().nextInt (999999));
}

BeatForgeProcessor::BeatForgeProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    for (auto& s : seeds) s.store (randomSeed());          // every time the plugin opens, everything is new
    harmonySeed.store (randomSeed());
    for (auto& h : layerHarm) h.store (harmonySeed.load());
}

bool BeatForgeProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo()
        || layouts.getMainOutputChannelSet() == juce::AudioChannelSet::mono();
}

// The plugin is silent. It only listens to the host so the MIDI files get the project's tempo.
void BeatForgeProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    buffer.clear();
    midi.clear();
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
            if (auto b = pos->getBpm())
                hostBpm.store (*b);
}

//==============================================================================
// A re-rolled layer takes the current progression; a locked layer never changes at all.
void BeatForgeProcessor::rollLayer (int layer)
{
    if (layer < 0 || layer >= gen::NumLayers) return;
    seeds[(size_t) layer].store (randomSeed());
    layerHarm[(size_t) layer].store (harmonySeed.load());
}

// New chord progression: every unlocked layer is re-harmonised (same rhythm, new chords).
void BeatForgeProcessor::rollHarmony()
{
    harmonySeed.store (randomSeed());
    for (int i = 0; i < gen::NumLayers; ++i)
        if (! layerLocked (i)) layerHarm[(size_t) i].store (harmonySeed.load());
}

void BeatForgeProcessor::rollAll()
{
    rollHarmony();
    for (int i = 0; i < gen::NumLayers; ++i)
        if (! layerLocked (i)) rollLayer (i);
}

int BeatForgeProcessor::numBars() const
{
    static const int bars[5] = { 1, 2, 4, 8, 16 };
    return bars[juce::jlimit (0, 4, (int) param ("bars"))];
}

double BeatForgeProcessor::tempo() const
{
    const double b = hostBpm.load();
    return juce::jlimit (30.0, 300.0, b > 0.0 ? b : (double) param ("bpm"));
}

gen::Params BeatForgeProcessor::paramsFor (int layer) const
{
    gen::Params p;
    p.key = (int) param ("key");
    p.scale = juce::jlimit (0, gen::kNumScales - 1, (int) param ("scale"));
    p.bars = numBars();
    p.density = layerDensity (layer);
    p.harmonySeed = layerHarm[(size_t) layer].load();
    return p;
}

uint64_t BeatForgeProcessor::clipSignature (int layer, bool includeDensity) const
{
    const gen::Params p = paramsFor (layer);
    uint64_t sig = seeds[(size_t) layer].load();
    const uint64_t vals[5] = { (uint64_t) p.key, (uint64_t) p.scale, (uint64_t) p.bars,
                               includeDensity ? (uint64_t) std::lround (p.density * 1000.0f) : (uint64_t) 0,
                               (uint64_t) p.harmonySeed };
    for (uint64_t v : vals)
        sig = sig * 1000003ull + v + 17ull;
    return sig;
}

gen::Clip BeatForgeProcessor::clipFor (int layer) const
{
    const gen::Params p = paramsFor (layer);
    const uint32_t seed = seeds[(size_t) layer].load();
    const uint64_t sig = clipSignature (layer, true);

    const juce::ScopedLock sl (cacheLock);
    auto& c = cache[(size_t) layer];
    if (! c.valid || c.sig != sig)
    {
        c.clip = gen::generate (layer, seed, p);
        c.sig = sig;
        c.valid = true;
    }
    return c.clip;
}

juce::StringArray BeatForgeProcessor::chordNames() const
{
    static const char* flatNames[12]  = { "C", "Db", "D", "Eb", "E", "F", "Gb", "G", "Ab", "A", "Bb", "B" };
    static const char* sharpNames[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    // spell chords the way a musician would for this key: sharps in D, A, E, B, F#, G; flats elsewhere
    static const int toMajor[5] = { 3, 0, 10, 8, 3 };            // minor, major, dorian, phrygian, harmonic minor -> relative major
    const int relMajor = (paramsFor (0).key + toMajor[juce::jlimit (0, 4, gen::scaleDef (paramsFor (0).scale).parent)]) % 12;
    const bool sharps = relMajor == 7 || relMajor == 2 || relMajor == 9 || relMajor == 4 || relMajor == 11 || relMajor == 6;
    const char* const* pcNames = sharps ? sharpNames : flatNames;
    const gen::Params p = paramsFor (0);
    const gen::Ctx c = gen::makeCtx (p);
    juce::StringArray out;
    for (int bar = 0; bar < 4; ++bar)
    {
        int root = 0, third = 0, fifth = 0;
        gen::chordNameInfo (c, bar, root, third, fifth);
        juce::String q = third == 3 ? "m" : "";
        if (fifth == 6) q = "dim"; else if (fifth == 8) q = "aug";
        out.add (juce::String (pcNames[root]) + q);
    }
    return out;
}

//==============================================================================
juce::File BeatForgeProcessor::folder() const
{
    auto dir = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("BeatForge");
    if (! dir.createDirectory().wasOk() || ! dir.isDirectory())
        dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("BeatForge");
    dir.createDirectory();
    return dir;
}

juce::File BeatForgeProcessor::fileForLayer (int layer) const
{
    const juce::String name = juce::String (kLayers[layer].name).removeCharacters (" -");
    return folder().getChildFile ("BeatForge_" + name + "_" + juce::String ((int) seeds[(size_t) layer].load()) + ".mid");
}

juce::File BeatForgeProcessor::fileForAll() const
{
    return folder().getChildFile ("BeatForge_ALL_" + juce::String ((int) harmonySeed.load()) + ".mid");
}

void BeatForgeProcessor::addTrack (juce::MidiFile& mf, int layer, const gen::Clip& clip, int channel) const
{
    juce::MidiMessageSequence seq;
    seq.addEvent (juce::MidiMessage::textMetaEvent (3, "BeatForge " + juce::String (kLayers[layer].name)));
    for (const auto& n : clip)
    {
        auto on = juce::MidiMessage::noteOn (channel, n.pitch, (juce::uint8) n.vel);
        on.setTimeStamp ((double) n.tick);
        auto off = juce::MidiMessage::noteOff (channel, n.pitch);
        off.setTimeStamp ((double) (n.tick + n.len));
        seq.addEvent (on);
        seq.addEvent (off);
    }
    seq.updateMatchedPairs();
    mf.addTrack (seq);
}

static bool saveMidi (juce::MidiFile& mf, const juce::File& dest)
{
    dest.deleteFile();
    if (auto os = dest.createOutputStream())
        return mf.writeTo (*os);
    return false;
}

bool BeatForgeProcessor::writeLayerFile (int layer, const juce::File& dest) const
{
    if (layer < 0 || layer >= gen::NumLayers) return false;
    const gen::Clip clip = clipFor (layer);
    if (clip.empty()) return false;

    juce::MidiFile mf;
    mf.setTicksPerQuarterNote (gen::PPQ);
    juce::MidiMessageSequence meta;
    meta.addEvent (juce::MidiMessage::tempoMetaEvent ((int) (60000000.0 / tempo())));
    meta.addEvent (juce::MidiMessage::timeSignatureMetaEvent (4, 4));
    mf.addTrack (meta);
    addTrack (mf, layer, clip, kLayers[layer].channelSolo);
    return saveMidi (mf, dest);
}

bool BeatForgeProcessor::writeAllFile (const juce::File& dest) const
{
    juce::MidiFile mf;
    mf.setTicksPerQuarterNote (gen::PPQ);
    juce::MidiMessageSequence meta;
    meta.addEvent (juce::MidiMessage::tempoMetaEvent ((int) (60000000.0 / tempo())));
    meta.addEvent (juce::MidiMessage::timeSignatureMetaEvent (4, 4));
    mf.addTrack (meta);

    int tracks = 0;
    for (int l = 0; l < gen::NumLayers; ++l)
        if (layerOn (l))
        {
            const gen::Clip clip = clipFor (l);
            if (clip.empty()) continue;
            addTrack (mf, l, clip, kLayers[l].channelAll);
            ++tracks;
        }
    return tracks > 0 && saveMidi (mf, dest);
}

//==============================================================================
juce::AudioProcessorEditor* BeatForgeProcessor::createEditor()
{
    return new BeatForgeEditor (*this);
}

void BeatForgeProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    juce::String s;
    for (auto& v : seeds) s += juce::String ((int) v.load()) + ",";
    apvts.state.setProperty ("seeds", s, nullptr);
    apvts.state.setProperty ("harmony", (int) harmonySeed.load(), nullptr);
    juce::String lh;
    for (auto& v : layerHarm) lh += juce::String ((int) v.load()) + ",";
    apvts.state.setProperty ("layerHarm", lh, nullptr);
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void BeatForgeProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
            const auto parts = juce::StringArray::fromTokens (apvts.state.getProperty ("seeds", "").toString(), ",", "");
            for (int i = 0; i < gen::NumLayers && i < parts.size(); ++i)
                if (parts[i].isNotEmpty()) seeds[(size_t) i].store ((uint32_t) parts[i].getIntValue());
            if (apvts.state.hasProperty ("harmony")) harmonySeed.store ((uint32_t) (int) apvts.state.getProperty ("harmony"));
            const auto lh = juce::StringArray::fromTokens (apvts.state.getProperty ("layerHarm", "").toString(), ",", "");
            for (int i = 0; i < gen::NumLayers; ++i)
                layerHarm[(size_t) i].store (i < lh.size() && lh[i].isNotEmpty() ? (uint32_t) lh[i].getIntValue() : harmonySeed.load());
        }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new BeatForgeProcessor();
}
