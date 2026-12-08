#pragma once
// BeatForge random MIDI generator. Pure C++ (no JUCE) so it can be tested on its own.
// Every layer is generated from (seed, key, scale, bars, density, harmony): the same inputs always give
// the same MIDI, and a new seed gives a new, different pattern.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <vector>

namespace gen
{
constexpr int PPQ = 960, STEP = 240, BAR = 3840;       // 16th note = 240 ticks, 4/4 bar = 3840

struct Note { int tick, len, pitch, vel; };
using Clip = std::vector<Note>;

// ---------------------------------------------------------------- randomness
struct Rng
{
    uint64_t s;
    explicit Rng (uint64_t seed)
    {
        s = seed * 0x9E3779B97F4A7C15ull + 0x1234567ull;
        if (s == 0) s = 1;
        for (int i = 0; i < 5; ++i) next();
    }
    uint32_t next() { s ^= s >> 12; s ^= s << 25; s ^= s >> 27; return (uint32_t) ((s * 0x2545F4914F6CDD1Dull) >> 32); }
    float f() { return (float) next() / 4294967296.0f; }
    int range (int lo, int hi) { if (hi <= lo) return lo; return std::min (hi, lo + (int) (f() * (float) (hi - lo + 1))); }
    bool chance (float p) { return f() < p; }
};

// ---------------------------------------------------------------- scales
struct ScaleDef { const char* name; int n; int s[7]; int parent; };
constexpr int kNumScales = 7;
inline const ScaleDef& scaleDef (int i)
{
    static const ScaleDef t[kNumScales] = {
        { "Minor",            7, { 0, 2, 3, 5, 7, 8, 10 }, 0 },
        { "Major",            7, { 0, 2, 4, 5, 7, 9, 11 }, 1 },
        { "Dorian",           7, { 0, 2, 3, 5, 7, 9, 10 }, 2 },
        { "Phrygian",         7, { 0, 1, 3, 5, 7, 8, 10 }, 3 },
        { "Harmonic Minor",   7, { 0, 2, 3, 5, 7, 8, 11 }, 4 },
        { "Minor Pentatonic", 5, { 0, 3, 5, 7, 10, 0, 0 }, 0 },
        { "Major Pentatonic", 5, { 0, 2, 4, 7, 9, 0, 0 },  1 },
    };
    return t[std::max (0, std::min (kNumScales - 1, i))];
}
inline int fdiv (int a, int b) { int q = a / b; if ((a % b != 0) && ((a < 0) != (b < 0))) --q; return q; }
inline int fmodp (int a, int b) { int r = a % b; return r < 0 ? r + b : r; }
inline int degNote (const ScaleDef& sc, int base, int degree) { return base + 12 * fdiv (degree, sc.n) + sc.s[fmodp (degree, sc.n)]; }
inline int pcOf (int pitch) { return fmodp (pitch, 12); }
inline int clampv (int v) { return std::max (1, std::min (127, v)); }
inline int fitRange (int p, int lo, int hi)
{
    if (hi - lo < 11) return std::max (lo, std::min (hi, p));
    while (p > hi) p -= 12;
    while (p < lo) p += 12;
    return p;
}

// ---------------------------------------------------------------- layers
enum Layer { Snare = 0, Hat, Open, Bass808, Lead, Synth, Flute, Piano, Pluck, Bells, Strings, Guitar, NumLayers };

struct Params
{
    int key = 5, scale = 0, bars = 4;
    float density = 0.5f;
    uint32_t harmonySeed = 1;
};

// One chord per bar from a random progression (shared by every harmonic layer so they fit together).
struct Ctx
{
    Params p;
    const ScaleDef* mel;
    const ScaleDef* par;
    int prog[4];
    uint32_t melMask = 0;
    int base() const { return 36 + p.key; }                       // pitch of degree 0
    int chordDeg (int bar) const { return prog[bar & 3]; }
    int chordPcs (int bar, int* pcs, bool seventh = false) const
    {
        const int r = chordDeg (bar), n = seventh ? 4 : 3;
        for (int k = 0; k < n; ++k) pcs[k] = pcOf (p.key + par->s[fmodp (r + 2 * k, 7)]);
        return n;
    }
};

inline Ctx makeCtx (const Params& p)
{
    static const int progs[10][4] = { {0,5,2,6}, {0,3,4,0}, {0,5,3,4}, {0,6,5,4}, {0,2,5,6},
                                      {0,3,5,4}, {1,4,0,5}, {0,4,5,3}, {0,5,6,4}, {5,3,0,4} };
    Ctx c;
    c.p = p; c.p.bars = std::max (1, std::min (16, p.bars));
    c.mel = &scaleDef (p.scale);
    c.par = &scaleDef (c.mel->parent);
    Rng r (p.harmonySeed * 2654435761u + 77u);
    const int* pr = progs[r.range (0, 9)];
    for (int i = 0; i < 4; ++i) c.prog[i] = pr[i];
    for (int k = 0; k < c.mel->n; ++k) c.melMask |= 1u << pcOf (p.key + c.mel->s[k]);
    return c;
}

inline bool inMask (uint32_t mask, int pitch) { return (mask >> pcOf (pitch)) & 1u; }

// Chord names for the header, e.g. "Fm", "Db", "Ab", "Eb".
inline int chordNameInfo (const Ctx& c, int bar, int& rootPc, int& third, int& fifth)
{
    const int r = c.chordDeg (bar);
    const int a = c.par->s[fmodp (r, 7)], b = c.par->s[fmodp (r + 2, 7)], d = c.par->s[fmodp (r + 4, 7)];
    rootPc = pcOf (c.p.key + a);
    third = fmodp (b - a, 12); fifth = fmodp (d - a, 12);
    return 0;
}

// ---------------------------------------------------------------- finishing: clean, trim, sort
inline void finish (Clip& n, int totalTicks)
{
    std::sort (n.begin(), n.end(), [] (const Note& a, const Note& b) { return a.tick != b.tick ? a.tick < b.tick : a.pitch < b.pitch; });
    for (auto& x : n)
    {
        x.vel = clampv (x.vel);
        x.pitch = std::max (0, std::min (127, x.pitch));
        x.tick = std::max (0, x.tick);
        x.len = std::max (20, std::min (x.len, totalTicks - x.tick));
    }
    n.erase (std::remove_if (n.begin(), n.end(), [&] (const Note& x) { return x.tick >= totalTicks; }), n.end());
    // two notes of the same pitch almost on top of each other: keep only the later one
    std::vector<bool> drop (n.size(), false);
    for (size_t i = 0; i < n.size(); ++i)
        for (size_t j = i + 1; j < n.size(); ++j)
            if (n[j].pitch == n[i].pitch) { if (n[j].tick - n[i].tick < 24) drop[i] = true; break; }
    { size_t w = 0; for (size_t i = 0; i < n.size(); ++i) if (! drop[i]) n[w++] = n[i]; n.resize (w); }
    // a note must end before the next note of the same pitch starts
    for (size_t i = 0; i < n.size(); ++i)
        for (size_t j = i + 1; j < n.size(); ++j)
            if (n[j].pitch == n[i].pitch)
            {
                if (n[i].tick + n[i].len > n[j].tick - 4) n[i].len = std::max (20, n[j].tick - 4 - n[i].tick);
                break;
            }
}

inline void removeRegion (Clip& out, int t0, int t1)
{
    out.erase (std::remove_if (out.begin(), out.end(), [&] (const Note& x) { return x.tick >= t0 && x.tick < t1; }), out.end());
}

// =============================================================== RHYTHM LAYERS
constexpr int NoteSnare = 38, NoteHat = 42, NoteOpen = 46;

inline Clip genSnare (uint32_t seed, const Ctx& c)
{
    Rng r (seed); Clip out;
    const float dens = c.p.density;
    static const int tmpl[4][4] = { { 1920, -1, -1, -1 }, { 960, 2880, -1, -1 }, { 1920, 3360, -1, -1 }, { 960, 2880, 3600, -1 } };
    const float w = r.f();
    const int ti = w < 0.45f ? 0 : w < 0.75f ? 1 : w < 0.90f ? 2 : 3;
    const int* anc = tmpl[ti];
    auto isAnchor = [&] (int tick) { for (int k = 0; k < 4; ++k) if (anc[k] == tick) return true; return false; };

    auto makeGhost = [&] (bool* gh)
    {
        for (int s = 0; s < 16; ++s)
        {
            const int tick = s * STEP;
            if (isAnchor (tick)) { gh[s] = false; continue; }
            const float p = isAnchor (tick + STEP) ? 0.10f + 0.30f * dens : 0.015f + 0.09f * dens;
            gh[s] = r.chance (p);
        }
    };
    bool base[16]; makeGhost (base);

    for (int bar = 0; bar < c.p.bars; ++bar)
    {
        bool gh[16]; std::copy (base, base + 16, gh);
        if (bar > 0 && ! r.chance (0.6f)) makeGhost (gh);
        const int b0 = bar * BAR;
        for (int k = 0; k < 4; ++k) if (anc[k] >= 0) out.push_back ({ b0 + anc[k], 140, NoteSnare, r.range (104, 122) });
        for (int s = 0; s < 16; ++s) if (gh[s]) out.push_back ({ b0 + s * STEP, 90, NoteSnare, r.range (28, 58) });

        const bool last = (bar % 4 == 3) || (bar == c.p.bars - 1 && c.p.bars > 1);
        if (last && r.chance (0.30f + 0.5f * dens))
        {
            const int type = r.range (0, 3);
            if (type == 3) { removeRegion (out, b0 + 3360, b0 + BAR); out.push_back ({ b0 + 3360, 110, NoteSnare, 100 }); out.push_back ({ b0 + 3600, 110, NoteSnare, 112 }); }
            else
            {
                const int cnt = type == 0 ? 4 : type == 1 ? 8 : 6, sp = type == 0 ? 240 : type == 1 ? 120 : 160;
                const int start = b0 + BAR - cnt * sp;
                removeRegion (out, start, b0 + BAR);
                for (int k = 0; k < cnt; ++k) out.push_back ({ start + k * sp, std::max (40, sp - 20), NoteSnare, 50 + (65 * k) / std::max (1, cnt - 1) });
            }
        }
    }
    finish (out, c.p.bars * BAR);
    return out;
}

inline Clip genHat (uint32_t seed, const Ctx& c)
{
    Rng r (seed); Clip out;
    const float dens = c.p.density;
    const int grid = r.chance (0.30f + 0.40f * (1.0f - dens)) ? 480 : 240;
    const int slots = BAR / grid;
    bool on[32]; int vel[32];
    auto fill = [&] ()
    {
        for (int s = 0; s < slots; ++s)
        {
            const int tick = s * grid;
            const bool strong = tick % 960 == 0, half = tick % 480 == 0;
            const float p = strong ? 0.97f : half ? (grid == 240 ? 0.85f : 0.95f) : 0.50f + 0.45f * dens;
            on[s] = r.chance (p);
            vel[s] = (strong ? 100 : half ? 78 : 58) + r.range (-10, 10);
        }
    };
    fill();

    for (int bar = 0; bar < c.p.bars; ++bar)
    {
        if (bar > 0 && r.chance (0.45f))                         // small change to the loop
            for (int m = r.range (1, 3); m > 0; --m) { const int s = r.range (0, slots - 1); if ((s * grid) % 960 != 0) on[s] = ! on[s]; }
        const int b0 = bar * BAR;
        for (int s = 0; s < slots; ++s) if (on[s]) out.push_back ({ b0 + s * grid, std::min (grid - 20, 150), NoteHat, vel[s] });

        const bool phraseEnd = bar % 4 == 3;
        if ((bar > 0 || r.chance (0.3f)) && r.chance (0.12f + 0.55f * dens * (phraseEnd ? 1.0f : 0.4f)))
        {
            const float w = r.f();
            const int cnt0 = w < 0.5f ? r.range (2, 4) : r.range (3, 6);
            const int sp = r.chance (0.5f) ? 120 : 160;
            const int cnt = std::min (cnt0 * 2, 8);
            const float w2 = r.f();
            const int start = b0 + (w2 < 0.6f ? 2880 : w2 < 0.85f ? 3360 : 1440);
            const int endT = std::min (b0 + BAR, start + cnt * sp);
            removeRegion (out, start, endT);
            const int mode = r.range (0, 2);                       // 0 rising, 1 falling, 2 accent
            for (int k = 0; k < cnt && start + k * sp < b0 + BAR; ++k)
            {
                const int v = mode == 0 ? 55 + (60 * k) / std::max (1, cnt - 1) : mode == 1 ? 115 - (55 * k) / std::max (1, cnt - 1) : (k % 2 ? 62 : 100);
                out.push_back ({ start + k * sp, std::max (30, sp - 30), NoteHat, v });
            }
        }
    }
    finish (out, c.p.bars * BAR);
    return out;
}

inline Clip genOpen (uint32_t seed, const Ctx& c)
{
    Rng r (seed); Clip out;
    const float dens = c.p.density;
    static const int cand[8] = { 480, 1440, 2400, 3360, 720, 1680, 2640, 3600 };
    static const float wt[8] = { 3, 3, 3, 3, 1, 1, 1, 1 };
    auto pick = [&] (bool* chosen)
    {
        std::fill (chosen, chosen + 8, false);
        const int cnt = std::max (1, std::min (4, (int) std::lround (1.0f + dens * 2.2f + (r.f() - 0.5f))));
        for (int n = 0; n < cnt; ++n)
        {
            float total = 0; for (int i = 0; i < 8; ++i) if (! chosen[i]) total += wt[i];
            float x = r.f() * total;
            for (int i = 0; i < 8; ++i) if (! chosen[i]) { x -= wt[i]; if (x <= 0) { chosen[i] = true; break; } }
        }
    };
    bool base[8]; pick (base);
    bool any = false;
    for (int bar = 0; bar < c.p.bars; ++bar)
    {
        bool cur[8]; std::copy (base, base + 8, cur);
        if (bar > 0 && r.chance (0.3f)) pick (cur);
        if (bar == 0 && r.chance (0.2f)) { std::fill (cur, cur + 8, false); }
        for (int i = 0; i < 8; ++i) if (cur[i]) { out.push_back ({ bar * BAR + cand[i], 360, NoteOpen, r.range (80, 112) }); any = true; }
    }
    if (! any) out.push_back ({ 1440, 360, NoteOpen, 100 });
    finish (out, c.p.bars * BAR);
    return out;
}

inline Clip gen808 (uint32_t seed, const Ctx& c)
{
    Rng r (seed); Clip out;
    const float dens = c.p.density;
    static const int favoured[8] = { 0, 3, 6, 8, 10, 11, 14, 4 };
    bool hit[16]; int kind[16];                                   // kind: 0 root 1 fifth 2 third 3 b7 4 octave
    auto make = [&] ()
    {
        std::fill (hit, hit + 16, false);
        hit[0] = r.chance (0.88f);
        const int target = 2 + (int) std::lround (dens * 4.0f + r.f() * 1.5f);
        int guard = 0;
        for (int n = (int) hit[0]; n < target && guard++ < 60;)
        {
            const int s = r.chance (0.7f) ? favoured[r.range (0, 7)] : r.range (1, 15);
            if (! hit[s]) { hit[s] = true; ++n; }
        }
        for (int s = 0; s < 16; ++s) { const float w = r.f(); kind[s] = w < 0.58f ? 0 : w < 0.70f ? 1 : w < 0.80f ? 2 : w < 0.90f ? 3 : 4; }
        kind[0] = r.chance (0.85f) ? 0 : kind[0];
    };
    make();
    const float slideP = 0.05f + 0.15f * dens;

    for (int bar = 0; bar < c.p.bars; ++bar)
    {
        if (bar > 0 && r.chance (0.35f)) { bool keep0 = hit[0]; make(); hit[0] = keep0 || hit[0]; }
        const int deg = c.chordDeg (bar);
        const int rootPc = pcOf (c.p.key + c.par->s[fmodp (deg, 7)]);
        const int rootP = 28 + fmodp (rootPc - 28, 12);                     // 28..39
        const int thirdPc = pcOf (c.p.key + c.par->s[fmodp (deg + 2, 7)]);
        const int fifthPc = pcOf (c.p.key + c.par->s[fmodp (deg + 4, 7)]);          // the chord's real fifth (not always +7)
        const int b7Pc = pcOf (c.p.key + c.par->s[fmodp (deg + 6, 7)]);
        int steps[16], n = 0;
        for (int s = 0; s < 16; ++s) if (hit[s]) steps[n++] = s;
        for (int k = 0; k < n; ++k)
        {
            const int s = steps[k];
            int pitch = rootP;
            switch (kind[s])
            {
                case 1: pitch = 28 + fmodp (fifthPc - 28, 12); if (pitch < rootP) pitch += 12; break;
                case 2: pitch = 28 + fmodp (thirdPc - 28, 12); if (pitch < rootP - 3) pitch += 12; break;
                case 3: pitch = 28 + fmodp (b7Pc - 28, 12); break;
                case 4: pitch = rootP + 12; break;
                default: break;
            }
            while (pitch > 50) pitch -= 12;                                         // shift by octaves only, so it stays in key
            while (pitch < 24) pitch += 12;
            const int nextStep = (k + 1 < n) ? steps[k + 1] : 16;
            int len = (nextStep - s) * STEP;
            const float w = r.f();
            if (w < 0.30f) len = std::min (len, (r.chance (0.5f) ? 1 : 2) * STEP);       // staccato
            else len -= r.range (0, 60);                                                   // slightly detached
            if (k + 1 < n && r.chance (slideP)) len += 70;                                 // overlap = glide into next note
            out.push_back ({ bar * BAR + s * STEP, std::max (60, len), pitch, k == 0 ? r.range (108, 127) : r.range (90, 118) });
        }
    }
    // a slide overlaps a different pitch; same-pitch overlaps get trimmed by finish()
    finish (out, c.p.bars * BAR);
    return out;
}

// =============================================================== MELODIC LAYERS
struct MSpec
{
    int lo, hi, center;
    int minHits, maxHits, lenMin, lenMax;
    int velLo, velHi;
    float legato;       // chance a note holds to the next onset
    int endRest;        // empty steps at the end of the bar (breath)
    float graceP;       // chance of a grace note before long notes
};
struct MNote { int step, len, off, vel; };

inline int degreeNearest (const ScaleDef& sc, int base, int pitch)
{
    int best = 0, bd = 1 << 20;
    for (int d = 0; d < 60; ++d) { const int dd = std::abs (degNote (sc, base, d) - pitch); if (dd < bd) { bd = dd; best = d; } }
    return best;
}

inline std::vector<MNote> makeMotif (Rng& r, const MSpec& sp, float dens)
{
    static const int intervals[10] = { -2, -1, -1, 0, 1, 1, 2, 3, -3, 2 };
    const int hits = std::max (1, std::min (14, (int) std::lround (sp.minHits + dens * (sp.maxHits - sp.minHits) + (r.f() - 0.5f) * 1.6f)));
    const int limit = 16 - sp.endRest;
    bool taken[16] = {};
    std::vector<int> steps;
    if (r.chance (0.8f)) { steps.push_back (0); taken[0] = true; }
    int guard = 0;
    while ((int) steps.size() < hits && guard++ < 200)
    {
        const float w = r.f();
        int s;
        if (w < 0.45f) s = 4 * r.range (0, 3);                  // on the beat
        else if (w < 0.80f) s = 2 + 4 * r.range (0, 3);         // off-beat 8th
        else s = r.range (0, 15);
        if (s < limit && ! taken[s]) { taken[s] = true; steps.push_back (s); }
    }
    std::sort (steps.begin(), steps.end());
    std::vector<MNote> m;
    int off = 0;
    for (size_t k = 0; k < steps.size(); ++k)
    {
        const int next = (k + 1 < steps.size()) ? steps[k + 1] : std::min (16, limit + (sp.endRest > 0 ? 0 : 0));
        const int maxLen = std::max (1, next - steps[k]);
        int len = r.chance (sp.legato) ? std::min (maxLen, sp.lenMax) : r.range (sp.lenMin, std::max (sp.lenMin, std::min (sp.lenMax, maxLen)));
        len = std::max (1, std::min (len, maxLen));
        if (k > 0)
        {
            int iv = intervals[r.range (0, 9)];
            if (std::abs (off + iv) > 4 && r.chance (0.65f)) iv = -iv;                   // pull back toward the centre
            off = std::max (-6, std::min (7, off + iv));
        }
        const int vel = r.range (sp.velLo, sp.velHi) + (steps[k] % 4 == 0 ? 8 : 0);
        m.push_back ({ steps[k], len, off, vel });
    }
    return m;
}

inline std::vector<MNote> varyMotif (Rng& r, std::vector<MNote> m, int strength)
{
    if (m.empty()) return m;
    const int shift = r.range (-2, 2);
    for (auto& n : m) n.off += shift * (strength > 1 ? 1 : 0);
    for (int k = 0; k < strength; ++k)
    {
        const int i = r.range (0, (int) m.size() - 1);
        switch (r.range (0, 3))
        {
            case 0: m[(size_t) i].off += r.chance (0.5f) ? 1 : -1; break;
            case 1: if (m.size() > 2) m.erase (m.begin() + i); break;
            case 2: m[(size_t) i].step = std::max (0, std::min (15, m[(size_t) i].step + (r.chance (0.5f) ? 1 : -1))); break;
            default: m[(size_t) i].len = std::max (1, m[(size_t) i].len + (r.chance (0.5f) ? 1 : -1)); break;
        }
    }
    std::sort (m.begin(), m.end(), [] (const MNote& a, const MNote& b) { return a.step < b.step; });
    for (size_t k = 0; k + 1 < m.size(); ++k) { if (m[k].step == m[k + 1].step) m[k + 1].step = std::min (15, m[k + 1].step + 1); m[k].len = std::min (m[k].len, std::max (1, m[k + 1].step - m[k].step)); }
    return m;
}

// Renders a one-bar motif over the chord progression with phrase structure: A, A', A, B (resolving).
inline void renderMotifBars (Rng& r, const Ctx& c, const MSpec& sp, Clip& out, bool graceAllowed)
{
    const auto A  = makeMotif (r, sp, c.p.density);
    const auto V1 = varyMotif (r, A, 1);
    const auto V2 = varyMotif (r, A, 3);
    const auto V3 = varyMotif (r, A, 2);
    const int base = c.base();

    for (int bar = 0; bar < c.p.bars; ++bar)
    {
        const int phrase = bar / 4, pos = bar % 4;
        const std::vector<MNote>* use = &A;
        if (pos == 1) use = (phrase % 2 == 1) ? &V3 : (r.chance (0.55f) ? &V1 : &A);
        else if (pos == 2) use = r.chance (0.65f) ? &A : &V1;
        else if (pos == 3) use = &V2;

        int pcs[4]; const int np = c.chordPcs (bar, pcs);
        // anchor = melody degree nearest to this bar's chord root, near the centre of the range
        int rootPc = pcs[0];
        int anchorPitch = fitRange (rootPc + 60, sp.center - 6, sp.center + 5);
        const int anchor = degreeNearest (*c.mel, base, anchorPitch);

        for (size_t k = 0; k < use->size(); ++k)
        {
            const MNote& n = (*use)[k];
            int deg = anchor + n.off;
            const bool lastNote = (pos == 3 && k + 1 == use->size());
            if (lastNote) deg = anchor;                                                    // phrase resolves to the chord root
            int pitch = degNote (*c.mel, base, deg);
            if (n.step % 4 == 0 && ! lastNote)                                             // strong beats lean on chord tones
            {
                bool isChord = false; for (int i = 0; i < np; ++i) if (pcOf (pitch) == pcs[i]) isChord = true;
                if (! isChord)
                    for (int d = 1; d <= 3 && ! isChord; ++d)
                        for (int sgn : { 1, -1 })
                        {
                            const int p2 = degNote (*c.mel, base, deg + sgn * d);
                            bool ok = false; for (int i = 0; i < np; ++i) if (pcOf (p2) == pcs[i]) ok = true;
                            if (ok) { pitch = p2; isChord = true; break; }
                        }
            }
            pitch = fitRange (pitch, sp.lo, sp.hi);
            const int t = bar * BAR + n.step * STEP;
            out.push_back ({ t, n.len * STEP - r.range (10, 40), pitch, n.vel });
            if (graceAllowed && n.len >= 3 && r.chance (sp.graceP))
                out.push_back ({ std::max (0, t - 70), 60, fitRange (degNote (*c.mel, base, deg + 1), sp.lo, sp.hi), std::max (30, n.vel - 35) });
        }
    }
}

inline Clip genLead (uint32_t seed, const Ctx& c)
{
    Rng r (seed); Clip out;
    renderMotifBars (r, c, { 62, 86, 74, 4, 9, 1, 4, 82, 115, 0.35f, 0, 0.0f }, out, false);
    finish (out, c.p.bars * BAR); return out;
}
inline Clip genFlute (uint32_t seed, const Ctx& c)
{
    Rng r (seed); Clip out;
    renderMotifBars (r, c, { 67, 93, 79, 2, 4, 3, 8, 58, 95, 0.85f, 2, 0.30f }, out, true);
    finish (out, c.p.bars * BAR); return out;
}
inline Clip genPluck (uint32_t seed, const Ctx& c)
{
    Rng r (seed); Clip out;
    renderMotifBars (r, c, { 55, 79, 67, 6, 11, 1, 1, 68, 110, 0.0f, 0, 0.0f }, out, false);
    for (auto& n : out) n.len = std::min (n.len, r.range (110, 190));
    finish (out, c.p.bars * BAR); return out;
}
inline Clip genBells (uint32_t seed, const Ctx& c)
{
    Rng r (seed); Clip out;
    Clip raw;
    renderMotifBars (r, c, { 72, 96, 84, 1, 4, 4, 12, 55, 98, 0.9f, 0, 0.0f }, raw, false);
    const bool echo = r.chance (0.5f);
    for (auto& n : raw)
    {
        out.push_back (n);
        if (echo) { out.push_back ({ n.tick + 3 * STEP, n.len, n.pitch, n.vel / 2 }); out.push_back ({ n.tick + 6 * STEP, n.len, n.pitch, n.vel / 4 }); }
    }
    finish (out, c.p.bars * BAR); return out;
}

inline Clip genPiano (uint32_t seed, const Ctx& c)
{
    Rng r (seed); Clip out;
    renderMotifBars (r, c, { 60, 84, 72, 3, 7, 2, 6, 70, 105, 0.5f, 0, 0.0f }, out, false);
    const int style = r.range (0, 2);                                   // left hand: root+fifth / broken chord / chord block
    for (int bar = 0; bar < c.p.bars; ++bar)
    {
        int pcs[4]; const int np = c.chordPcs (bar, pcs); (void) np;
        const int b0 = bar * BAR;
        const int root = fitRange (pcs[0] + 36, 36, 50);
        const int fifth = root + fmodp (pcs[2] - pcs[0], 12);                  // the chord's real fifth
        const int third = fitRange (pcs[1] + 48, root + 2, root + 16);
        if (style == 0) { out.push_back ({ b0, 1800, root, 78 }); out.push_back ({ b0, 1800, fifth, 66 }); out.push_back ({ b0 + 1920, 1800, root, 72 }); out.push_back ({ b0 + 1920, 1800, fifth, 62 }); }
        else if (style == 1)
        {
            const int seq[8] = { root, fifth, root + 12, third + 12, root + 12, fifth, third, fifth };
            for (int i = 0; i < 8; ++i) out.push_back ({ b0 + i * 480, 440, seq[i], 66 + (i % 2 ? -6 : 8) });
        }
        else { out.push_back ({ b0, BAR - 60, root, 80 }); out.push_back ({ b0, BAR - 60, fifth, 68 }); out.push_back ({ b0, BAR - 60, third + 12, 64 }); }
    }
    finish (out, c.p.bars * BAR); return out;
}

inline Clip genSynth (uint32_t seed, const Ctx& c)
{
    Rng r (seed); Clip out;
    const int pattern = r.range (0, 4);                  // up, down, ping-pong, skip, random walk
    const int rate = r.chance (0.65f) ? STEP : 2 * STEP;
    const int gate = r.range (1, 2);
    const float rest = 0.06f + (1.0f - c.p.density) * 0.22f;
    for (int bar = 0; bar < c.p.bars; ++bar)
    {
        int pcs[4]; const int np = c.chordPcs (bar, pcs, true);
        std::vector<int> pool;
        for (int oct = 0; oct < 2; ++oct)
            for (int i = 0; i < np; ++i) { const int p = 48 + pcs[i] + 12 * oct; pool.push_back (p < 48 ? p + 12 : p); }
        std::sort (pool.begin(), pool.end()); pool.erase (std::unique (pool.begin(), pool.end()), pool.end());
        const int n = (int) pool.size();
        int idx = 0, dir = 1;
        const int slots = BAR / rate;
        for (int s = 0; s < slots; ++s)
        {
            int pi;
            switch (pattern)
            {
                case 0: pi = s % n; break;
                case 1: pi = n - 1 - (s % n); break;
                case 2: { const int cyc = std::max (1, 2 * n - 2); const int q = s % cyc; pi = q < n ? q : cyc - q; break; }
                case 3: { static const int sk[4] = { 0, 2, 1, 3 }; pi = (sk[s % 4] + (s / 4) * 1) % n; break; }
                default: { idx += dir * r.range (1, 2); if (idx >= n) { idx = n - 2; dir = -1; } if (idx < 0) { idx = 1; dir = 1; } idx = std::max (0, std::min (n - 1, idx)); pi = idx; }
            }
            if (r.chance (rest) && s % (4 * (STEP / rate == 1 ? 1 : 1)) != 0) continue;
            int pitch = pool[(size_t) pi];
            if (s == slots - 1 && r.chance (0.25f)) pitch += 12;            // octave pop at the end of the bar
            out.push_back ({ bar * BAR + s * rate, gate * STEP - 30, pitch, (s * rate) % 960 == 0 ? 104 : 74 + r.range (-6, 6) });
        }
    }
    finish (out, c.p.bars * BAR); return out;
}

inline Clip genStrings (uint32_t seed, const Ctx& c)
{
    Rng r (seed); Clip out;
    const bool seventh = r.chance (0.35f);
    std::vector<int> prev;
    int holdStart = -1;
    for (int bar = 0; bar < c.p.bars; ++bar)
    {
        int pcs[4]; const int np = c.chordPcs (bar, pcs, seventh);
        // inversions / octaves, pick the voicing that moves least from the previous chord
        std::vector<int> best; int bestCost = 1 << 28;
        for (int rot = 0; rot < np; ++rot)
            for (int shift : { -12, 0, 12 })
            {
                std::vector<int> v; int cur = 0;
                for (int i = 0; i < np; ++i)
                {
                    int p = 48 + shift + pcs[(rot + i) % np];            // 48 = C3, so the pitch class stays in key
                    p = fitRange (p, 40, 90);
                    if (i == 0) cur = p; else { while (p <= cur) p += 12; cur = p; }
                    v.push_back (p);
                }
                if (v.front() < 45 || v.back() > 82) continue;
                int cost = 0;
                if (! prev.empty()) { for (size_t i = 0; i < v.size() && i < prev.size(); ++i) cost += std::abs (v[i] - prev[i]); }
                else cost = std::abs (v.front() - 55);
                if (cost < bestCost) { bestCost = cost; best = v; }
            }
        if (best.empty()) { int cur = 48 + pcs[0]; for (int i = 0; i < np; ++i) { int p = 48 + pcs[i]; while (p <= cur && i > 0) p += 12; cur = p; best.push_back (p); } }
        const bool same = (bar > 0 && c.chordDeg (bar) == c.chordDeg (bar - 1) && best == prev);
        if (same && holdStart >= 0 && r.chance (0.7f))                          // repeat chord: keep holding
        { for (auto& n : out) if (n.tick >= holdStart && n.tick < bar * BAR && n.tick + n.len >= bar * BAR - 80) n.len += BAR; }
        else
        {
            holdStart = bar * BAR;
            for (size_t i = 0; i < best.size(); ++i) out.push_back ({ bar * BAR + (int) i * r.range (0, 12), BAR - 50, best[i], 70 + r.range (-8, 10) });
        }
        prev = best;
    }
    finish (out, c.p.bars * BAR); return out;
}

inline Clip genGuitar (uint32_t seed, const Ctx& c)
{
    Rng r (seed); Clip out;
    const bool strum = r.chance (0.6f);
    static const int rhythms[4][6] = { { 0, 6, 8, 10, 14, -1 }, { 0, 4, 6, 10, 12, -1 }, { 0, 8, 10, -1, -1, -1 }, { 0, 3, 6, 8, 11, 14 } };
    const int* rh = rhythms[r.range (0, 3)];
    static const int pickPat[4][8] = { { 0, 2, 3, 2, 1, 2, 3, 2 }, { 0, 1, 2, 3, 4, 3, 2, 1 }, { 0, 3, 2, 3, 1, 3, 2, 3 }, { 0, 2, 1, 2, 3, 2, 4, 2 } };
    const int* pp = pickPat[r.range (0, 3)];
    for (int bar = 0; bar < c.p.bars; ++bar)
    {
        const int deg = c.chordDeg (bar);
        const int b0 = bar * BAR;
        const int rootPc = pcOf (c.p.key + c.par->s[fmodp (deg, 7)]);
        const int thirdPc = pcOf (c.p.key + c.par->s[fmodp (deg + 2, 7)]);
        const int fifthPc = pcOf (c.p.key + c.par->s[fmodp (deg + 4, 7)]);
        const int root = 40 + fmodp (rootPc - 40, 12);                         // E2 .. D#3
        int v[5];
        v[0] = root;
        v[1] = v[0] + 1; while (pcOf (v[1]) != fifthPc) ++v[1];
        v[2] = v[1] + 1; while (pcOf (v[2]) != rootPc) ++v[2];
        v[3] = v[2] + 1; while (pcOf (v[3]) != thirdPc) ++v[3];
        v[4] = v[3] + 1; while (pcOf (v[4]) != fifthPc) ++v[4];
        if (strum)
        {
            int nStr = 0; while (nStr < 6 && rh[nStr] >= 0) ++nStr;
            for (int k = 0; k < nStr; ++k)
            {
                const int s = rh[k];
                const int nextS = (k + 1 < nStr) ? rh[k + 1] : 16;
                const bool up = (s % 4 != 0);                                  // off-beats are up-strums
                const int len = std::max (90, (nextS - s) * STEP - r.range (20, 80));
                const int first = up ? 1 : 0, cnt = up ? 4 : 5;
                for (int i = 0; i < cnt; ++i)
                {
                    const int idx = up ? 4 - i : first + i;                    // up-strum plays high to low
                    if (idx < 0 || idx > 4) continue;
                    out.push_back ({ b0 + s * STEP + i * r.range (14, 24), len, v[idx], (up ? 66 : 90) + r.range (-8, 8) });
                }
            }
        }
        else
        {
            const int rate = r.chance (0.5f) ? 480 : 240;
            const int slots = BAR / rate;
            for (int s = 0; s < slots; ++s)
                out.push_back ({ b0 + s * rate, rate * 2 - 30, v[pp[s % 8]], (s % 2 == 0 ? 92 : 70) + r.range (-6, 6) });
        }
    }
    finish (out, c.p.bars * BAR); return out;
}

inline Clip generate (int layer, uint32_t seed, const Params& p)
{
    const Ctx c = makeCtx (p);
    switch (layer)
    {
        case Snare:   return genSnare (seed, c);
        case Hat:     return genHat (seed, c);
        case Open:    return genOpen (seed, c);
        case Bass808: return gen808 (seed, c);
        case Lead:    return genLead (seed, c);
        case Synth:   return genSynth (seed, c);
        case Flute:   return genFlute (seed, c);
        case Piano:   return genPiano (seed, c);
        case Pluck:   return genPluck (seed, c);
        case Bells:   return genBells (seed, c);
        case Strings: return genStrings (seed, c);
        case Guitar:  return genGuitar (seed, c);
        default:      return {};
    }
}
} // namespace gen
