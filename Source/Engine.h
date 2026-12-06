#pragma once
#include "Patterns.h"

// The one place that decides which notes play on each 16th-note step.
// The audio engine, the grid display and the MIDI export all use it, so they
// can never disagree with each other.

enum { LayerDrum = 0, LayerBass = 1, LayerChord = 2, LayerLead = 3 };
enum { NoteKick = 36, NoteSnare = 38, NoteClap = 39, NoteHat = 42, NoteOpen = 46 };

struct NoteEvent
{
    int layer = 0;
    int note = 0;          // MIDI note number
    int lengthSteps = 1;   // length in 16th notes (drums ignore it)
    float vel = 0.0f;      // 0..1
    bool slide = false;    // 808 glides into this note
};

struct EngineSettings
{
    int style = 0, bassPattern = 0, key = 5, scale = 0;
    int chordRhythm = 0, chordOct = 0, melOct = 0;
    uint32_t seed = 1;
    float humanize = 0.5f, melDensity = 0.5f;
    bool chordsOn = true, melodyOn = true;
};

// custom = optional 5x16 drum grid (kick, snare, clap, hat, open) that replaces the style's
// drum pattern; pass nullptr to use the style. Returns the number of events written.
inline int generateStep (int64_t g, const EngineSettings& s, const char* custom, NoteEvent* out, int maxOut)
{
    const StyleDef& st = kStyles[std::max (0, std::min (kNumStyles - 1, s.style))];
    const int i = (int) (((g % 16) + 16) % 16);
    const int64_t bar = (g - i) / 16;
    const bool endOfPhrase = (((bar % 4) + 4) % 4) == 3;
    const float h = s.humanize;
    const float sv = st.vel;
    int n = 0;

    auto push = [&] (int layer, int note, int len, float v, bool slide)
    {
        if (n < maxOut) { out[n].layer = layer; out[n].note = note; out[n].lengthSteps = len;
                          out[n].vel = v; out[n].slide = slide; ++n; }
    };
    auto vel = [&] (uint32_t inst, float base)
    {
        const float r = hash01 (s.seed, g, inst);
        return base * (1.0f + (r - 0.5f) * 0.24f * h * 2.0f) * sv;
    };
    auto row = [&] (int r) -> const char*
    {
        if (custom != nullptr) return custom + r * 16;
        switch (r) { case 0: return st.kick; case 1: return st.snare; case 2: return st.clap;
                     case 3: return st.hat;  default: return st.open; }
    };

    // ---------------- drums ----------------
    if (row (0)[i] == 'x')                                    push (LayerDrum, NoteKick, 1, vel (0, 1.0f), false);
    else if (hash01 (s.seed, g, 10) < 0.04f * h)              push (LayerDrum, NoteKick, 1, vel (1, 0.5f), false);   // ghost kick

    if (row (1)[i] == 'x') push (LayerDrum, NoteSnare, 1, vel (2, 0.9f), false);
    if (row (2)[i] == 'x') push (LayerDrum, NoteClap,  1, vel (3, 0.7f), false);

    const char hc = row (3)[i];
    float hatVel = (hc == 'x') ? 0.85f : (hc == 'o') ? 0.55f : 0.0f;
    if (endOfPhrase && st.roll && i >= 12) hatVel = 0.4f + 0.1f * (float) (i - 12);   // build-up
    if (hatVel > 0.0f) push (LayerDrum, NoteHat, 1, vel (4, hatVel), false);
    if (row (4)[i] == 'x') push (LayerDrum, NoteOpen, 1, vel (5, 0.8f), false);

    if (endOfPhrase && ! st.roll && i >= 13 && hash01 (s.seed, bar, 20) < 0.7f)       // snare fill
        push (LayerDrum, NoteSnare, 1, vel (6, 0.6f), false);

    // ---------------- 808 bass ----------------
    {
        const BassPattern bp = makeBassPattern (s.bassPattern, st, s.seed, bar);
        const int rootMidi = 24 + s.key;
        for (int k = 0; k < bp.count; ++k)
            if (bp.n[k].step == i)
                push (LayerBass, rootMidi + bp.n[k].semitones, bp.n[k].length, 0.9f, bp.n[k].slide);
    }

    const int* scale = kScales[std::max (0, std::min (4, s.scale))];

    // ---------------- chords ----------------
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
                    push (LayerChord, degreeToNote (scale, base, degs[k]), 16, vel (8 + (uint32_t) k, 0.7f), false);
        }
        else if (s.chordRhythm == 1)
        {
            const bool stab = (i == 0) || ((i == 3 || i == 6 || i == 10 || i == 12) && hash01 (s.seed, g, 30) < 0.8f);
            if (stab)
                for (int k = 0; k < nd; ++k)
                    push (LayerChord, degreeToNote (scale, base, degs[k]), 2, vel (8 + (uint32_t) k, 0.7f), false);
        }
        else
        {
            push (LayerChord, degreeToNote (scale, base, degs[i % nd]) + (((i / 4) % 2) ? 12 : 0),
                  1, vel (12, 0.65f), false);
        }
    }

    // ---------------- melody ----------------
    if (s.melodyOn)
    {
        const MelodyBar mb = makeMelodyBar (st, s.seed, bar, s.melDensity);
        if (mb.hit[i])
        {
            const int melBase = 60 + s.key - (s.key > 6 ? 12 : 0) + 12 * s.melOct;
            push (LayerLead, degreeToNote (scale, melBase, mb.deg[i]), mb.len[i], vel (13, 0.8f), false);
        }
    }
    return n;
}
