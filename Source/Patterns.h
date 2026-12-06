#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>

// Pattern data: 16 steps per bar. 'x' = hit, 'o' = soft hit, '.' = rest.
struct BassNote { int step; int semitones; int length; bool slide; };

struct StyleDef
{
    const char* name;
    float swing;      // default swing (0..0.4)
    float vel;        // overall velocity scale
    bool  roll;       // hat roll at phrase end (else snare fill)
    const char* kick;
    const char* snare;
    const char* clap;
    const char* hat;
    const char* open;
    BassNote bass[6];
    int nBass;
    int prog[4];      // chord progression as scale degrees (0 = first degree)
    bool sevenths;    // add the 7th to each chord
};

static const StyleDef kStyles[] = {
    { "Trap (~140 BPM)", 0.00f, 1.0f, true,
      "x.......x.x.....", "........x.......", "........x.......",
      "xoxoxoxoxoxoxoxo", "..............x.",
      { {0,0,6,false}, {8,0,2,false}, {10,3,4,false}, {14,-2,2,false} }, 4, {0,5,2,6}, false },

    { "Boom Bap (~90 BPM)", 0.25f, 1.0f, false,
      "x.....x...x.....", "....x.......x...", "....x.......x...",
      "x.x.x.x.x.x.x.x.", "......x.......x.",
      { {0,0,3,false}, {6,0,2,false}, {10,5,3,false}, {14,3,2,false} }, 4, {0,3,4,0}, false },

    { "House (~124 BPM)", 0.08f, 1.0f, false,
      "x...x...x...x...", "....x.......x...", "....x.......x...",
      "..x...x...x...x.", "..x...x...x...x.",
      { {2,0,2,false}, {6,0,2,false}, {10,7,2,false}, {14,5,2,false} }, 4, {0,5,3,6}, false },

    { "Drill (~142 BPM)", 0.00f, 1.0f, true,
      "x..x......x.x...", "........x.......", "........x.......",
      "x.xoxxx.xoxxx.xo", "......x.........",
      { {0,0,3,true}, {3,5,5,false}, {8,0,2,false}, {10,-2,2,true}, {12,0,4,false} }, 5, {0,5,6,4}, false },

    { "Lo-Fi (~75 BPM)", 0.30f, 0.7f, false,
      "x.....x..x......", "....x.......x...", "................",
      "x.o.x.o.x.o.x.o.", "..............x.",
      { {0,0,4,false}, {6,0,2,false}, {8,5,4,false}, {14,3,2,false} }, 4, {1,4,0,5}, true },

    { "Dubstep (~140 BPM)", 0.00f, 1.0f, false,
      "x.........x.....", "........x.......", "........x.......",
      "x.x.x.x.x.x.x.x.", "..x.....x.....x.",
      { {0,0,8,false}, {8,0,4,false}, {12,-2,4,false} }, 3, {0,0,5,6}, false },
};
static const int kNumStyles = (int) (sizeof (kStyles) / sizeof (kStyles[0]));

struct BassPattern { BassNote n[8]; int count = 0; };

// Deterministic 0..1 hash so the same seed always gives the same beat.
inline float hash01 (uint32_t seed, int64_t a, uint32_t b)
{
    uint64_t x = (uint64_t) seed * 0x9E3779B97F4A7C15ull
               ^ ((uint64_t) a + 0x7F4A7C15ull) * 0xBF58476D1CE4E5B9ull
               ^ ((uint64_t) b + 1ull) * 0x94D049BB133111EBull;
    x ^= x >> 30; x *= 0xBF58476D1CE4E5B9ull;
    x ^= x >> 27; x *= 0x94D049BB133111EBull;
    x ^= x >> 31;
    return (float) ((x >> 11) * (1.0 / 9007199254740992.0));
}

// kind: 0 style default, 1 sustained, 2 octave bounce, 3 offbeat, 4 random
inline BassPattern makeBassPattern (int kind, const StyleDef& st, uint32_t seed, int64_t bar)
{
    BassPattern p;
    auto add = [&] (int s, int semi, int len, bool slide = false) { if (p.count < 8) p.n[p.count++] = { s, semi, len, slide }; };

    switch (kind)
    {
        case 1: add (0, 0, 16); break;
        case 2: add (0,0,2); add (4,12,2); add (8,0,2); add (12,12,2); break;
        case 3: add (2,0,2); add (6,0,2); add (10,0,2); add (14,0,2); break;
        case 4:
        {
            static const int choices[8] = { 0, 0, 0, 3, 5, 7, -2, 10 };
            int steps[6]; int n = 0;
            steps[n++] = 0;
            for (int s = 1; s < 16 && n < 6; ++s)
                if (hash01 (seed, bar, 100 + (uint32_t) s) < 0.28f) steps[n++] = s;
            for (int k = 0; k < n; ++k)
            {
                int next = (k + 1 < n) ? steps[k + 1] : 16;
                int semi = choices[(int) (hash01 (seed, bar, 200 + (uint32_t) k) * 8.0f) & 7];
                add (steps[k], semi, next - steps[k], hash01 (seed, bar, 300 + (uint32_t) k) < 0.15f);
            }
            break;
        }
        default:
            for (int k = 0; k < st.nBass; ++k) add (st.bass[k].step, st.bass[k].semitones, st.bass[k].length, st.bass[k].slide);
            break;
    }
    return p;
}


//==============================================================================
// Scales, chords and melody
static const char* const kScaleNames[5] = { "Minor", "Major", "Dorian", "Phrygian", "Harmonic Minor" };
static const int kScales[5][7] = {
    { 0, 2, 3, 5, 7, 8, 10 },
    { 0, 2, 4, 5, 7, 9, 11 },
    { 0, 2, 3, 5, 7, 9, 10 },
    { 0, 1, 3, 5, 7, 8, 10 },
    { 0, 2, 3, 5, 7, 8, 11 },
};

inline int mod7 (int d) { return ((d % 7) + 7) % 7; }

// Scale degree (may be negative or above 6) -> MIDI note number.
inline int degreeToNote (const int* scale, int base, int degree)
{
    int octave = (degree - mod7 (degree)) / 7;
    return base + 12 * octave + scale[mod7 (degree)];
}

inline float midiToHz (int note) { return 440.0f * std::pow (2.0f, ((float) note - 69.0f) / 12.0f); }

struct MelodyBar { bool hit[16]; int deg[16]; int len[16]; };

// Stateless: the same (seed, bar) always gives the same melody, even after the
// host jumps around the timeline.
inline MelodyBar makeMelodyBar (const StyleDef& st, uint32_t seed, int64_t bar, float density)
{
    MelodyBar m {};
    const int root = st.prog[(int) (((bar % 4) + 4) % 4)];

    bool chordSet[7] = {};
    const int nTones = st.sevenths ? 4 : 3;
    for (int k = 0; k < nTones; ++k) chordSet[mod7 (root + 2 * k)] = true;

    int hits[16]; int n = 0;
    for (int i = 0; i < 16; ++i)
    {
        float p = density * ((i % 4 == 0) ? 1.0f : 0.55f);
        if (i == 0 || hash01 (seed, bar, 300 + (uint32_t) i) < p) hits[n++] = i;
    }

    static const int moves[7]   = { -2, -1, -1, 0, 1, 1, 2 };
    static const int lengths[5] = { 1, 2, 2, 3, 4 };
    int deg = root + 3;

    for (int k = 0; k < n; ++k)
    {
        const int i = hits[k];
        deg = std::max (0, std::min (11, deg + moves[(int) (hash01 (seed, bar, 400 + (uint32_t) i) * 7.0f) % 7]));

        if (i % 4 == 0 && ! chordSet[mod7 (deg)])     // snap strong beats to a chord tone
        {
            int best = deg, bestKey = 1 << 30;
            for (int d = deg - 3; d <= deg + 3; ++d)
            {
                int key = (chordSet[mod7 (d)] ? 0 : 900) + std::abs (d - deg);
                if (key < bestKey) { bestKey = key; best = d; }
            }
            deg = std::max (0, std::min (11, best));
        }

        const int next = (k + 1 < n) ? hits[k + 1] : 16;
        m.hit[i] = true;
        m.deg[i] = deg;
        m.len[i] = std::min (next - i, lengths[(int) (hash01 (seed, bar, 500 + (uint32_t) i) * 5.0f) % 5]);
    }
    return m;
}
