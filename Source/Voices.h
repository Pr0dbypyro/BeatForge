#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

// All sounds are synthesized in real time: no samples needed.
class BeatVoices
{
public:
    void prepare (double sr) { sampleRate = (float) sr; reset(); }

    void reset()
    {
        kT = sT = cT = hT = oT = 1.0e9f;
        bActive = false;
        n1 = n2 = 0.0f;
    }

    void triggerKick  (float v) { kT = 0.0f; kPhase = 0.0f; kVel = v; }
    void triggerSnare (float v) { sT = 0.0f; sPhase = 0.0f; sVel = v; }
    void triggerClap  (float v) { cT = 0.0f; cVel = v; }
    void triggerHat   (float v) { hT = 0.0f; hVel = v; oT = 1.0e9f; } // closed hat chokes open hat
    void triggerOpen  (float v) { oT = 0.0f; oVel = v; }
    void triggerBass  (float freq, float lenSeconds, float v)
    {
        bActive = true; bT = 0.0f; bPhase = 0.0f;
        bFreq = freq; bLen = std::max (0.05f, lenSeconds); bVel = v;
    }

    float process()
    {
        const float dt = 1.0f / sampleRate;
        const float twoPi = 6.28318530718f;
        float out = 0.0f;

        if (kT < 0.6f)
        {
            float f = 45.0f + 110.0f * std::exp (-kT / 0.03f);
            kPhase += twoPi * f * dt;
            out += std::sin (kPhase) * std::exp (-kT / 0.18f) * kVel;
            kT += dt;
        }

        if (sT < 0.4f)
        {
            sPhase += twoPi * 190.0f * dt;
            float tone  = std::sin (sPhase) * std::exp (-sT / 0.05f) * 0.5f;
            float noise = nextNoise() * std::exp (-sT / 0.08f) * 0.7f;
            out += (tone + noise) * sVel;
            sT += dt;
        }

        if (cT < 0.4f)
        {
            float env = 0.0f;
            for (int k = 0; k < 3; ++k)
            {
                float off = 0.012f * (float) k;
                if (cT >= off) env += std::exp (-(cT - off) / 0.012f);
            }
            env += 0.4f * std::exp (-cT / 0.09f);
            out += nextNoise() * env * 0.5f * cVel;
            cT += dt;
        }

        if (hT < 0.2f || oT < 0.5f)
        {
            // crude high-pass on noise = "tss"
            float n = nextNoise();
            float hp = n - 2.0f * n1 + n2;
            n2 = n1; n1 = n;
            if (hT < 0.2f) { out += hp * std::exp (-hT / 0.025f) * 0.35f * hVel; hT += dt; }
            if (oT < 0.5f) { out += hp * std::exp (-oT / 0.18f)  * 0.35f * oVel; oT += dt; }
        }

        if (bActive)
        {
            float f = bFreq * (1.0f + 0.5f * std::exp (-bT / 0.02f));
            bPhase += twoPi * f * dt;
            float env = std::exp (-bT / (bLen * 0.6f));
            if (bT > bLen) env *= std::max (0.0f, 1.0f - (bT - bLen) / 0.01f);
            out += std::tanh (2.2f * std::sin (bPhase) * env) * 0.8f * bVel;
            bT += dt;
            if (bT > bLen + 0.01f) bActive = false;
            if (bPhase > 1.0e4f) bPhase = std::fmod (bPhase, twoPi);
        }

        return out;
    }

private:
    float nextNoise()
    {
        seed = seed * 1664525u + 1013904223u;
        return (float) (int32_t) seed / 2147483648.0f;
    }

    float sampleRate = 44100.0f;
    uint32_t seed = 22222u;
    float n1 = 0.0f, n2 = 0.0f;

    float kT = 1.0e9f, kPhase = 0.0f, kVel = 0.0f;
    float sT = 1.0e9f, sPhase = 0.0f, sVel = 0.0f;
    float cT = 1.0e9f, cVel = 0.0f;
    float hT = 1.0e9f, hVel = 0.0f;
    float oT = 1.0e9f, oVel = 0.0f;
    bool  bActive = false;
    float bT = 0.0f, bPhase = 0.0f, bFreq = 55.0f, bLen = 0.2f, bVel = 0.0f;
};


// A small polyphonic additive synth, used for both the chord pad and the lead.
struct SynthConfig
{
    float attack  = 0.01f;
    float release = 0.1f;
    float detune  = 0.003f;    // +/- fraction, gives a gentle chorus
    float h2 = 0.4f, h3 = 0.2f, h4 = 0.1f;   // harmonic mix
    float amp = 0.12f;
};

class SynthBank
{
public:
    void prepare (double sr, const SynthConfig& c) { sampleRate = (float) sr; cfg = c; reset(); }
    void reset() { for (auto& v : voices) v.active = false; }

    void trigger (float freq, float lenSeconds, float vel)
    {
        Voice* v = nullptr;
        for (auto& x : voices) if (! x.active) { v = &x; break; }
        if (v == nullptr)                                   // steal the oldest voice
        {
            v = &voices[0];
            for (auto& x : voices) if (x.t > v->t) v = &x;
        }
        v->active = true; v->f = freq; v->t = 0.0f; v->vel = vel;
        v->len = std::max (0.03f, lenSeconds);
        v->p1 = v->p2 = 0.0f;
    }

    float process()
    {
        const float dt = 1.0f / sampleRate;
        const float twoPi = 6.28318530718f;
        float out = 0.0f;

        for (auto& v : voices)
        {
            if (! v.active) continue;

            v.p1 += twoPi * v.f * (1.0f + cfg.detune) * dt;
            v.p2 += twoPi * v.f * (1.0f - cfg.detune) * dt;
            if (v.p1 > 6000.0f) v.p1 = std::fmod (v.p1, twoPi);
            if (v.p2 > 6000.0f) v.p2 = std::fmod (v.p2, twoPi);

            float env = std::min (1.0f, v.t / cfg.attack);
            if (v.t > v.len) env *= std::max (0.0f, 1.0f - (v.t - v.len) / cfg.release);

            out += 0.5f * (wave (v.p1) + wave (v.p2)) * env * v.vel * cfg.amp;

            v.t += dt;
            if (v.t > v.len + cfg.release) v.active = false;
        }
        return out;
    }

private:
    struct Voice { bool active = false; float f = 0, p1 = 0, p2 = 0, t = 0, len = 0, vel = 0; };

    float wave (float p) const
    {
        return std::sin (p) + cfg.h2 * std::sin (2.0f * p) + cfg.h3 * std::sin (3.0f * p) + cfg.h4 * std::sin (5.0f * p);
    }

    Voice voices[8];
    SynthConfig cfg;
    float sampleRate = 44100.0f;
};
