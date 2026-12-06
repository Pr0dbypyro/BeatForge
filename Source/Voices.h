#pragma once
#include "Dsp.h"

// ============================================================================
// Drums + 808, all synthesized in real time (no samples).
// ============================================================================
struct DrumFrame { float kick = 0, snare = 0, hat = 0, bass = 0; };

class BeatVoices
{
public:
    void prepare (double sr)
    {
        sampleRate = (float) sr;
        snareHp.setCutoff (1000.0f, sampleRate);  snareLp.setCutoff (6000.0f, sampleRate);  snareLp2.setCutoff (6000.0f, sampleRate);
        clapHp.setCutoff  (800.0f, sampleRate);   clapLp.setCutoff  (3500.0f, sampleRate);  clapLp2.setCutoff  (3500.0f, sampleRate);
        hatHp1.setCutoff  (6500.0f, sampleRate);  hatHp2.setCutoff  (6500.0f, sampleRate);
        hatHp3.setCutoff  (6500.0f, sampleRate);  hatHp4.setCutoff  (6500.0f, sampleRate);
        hatLp.setCutoff   (12000.0f, sampleRate);
        reset();
    }

    void reset()
    {
        kT = sT = cT = hT = oT = 1.0e9f;
        bActive = false;
        snareHp.reset(); snareLp.reset(); snareLp2.reset(); clapHp.reset(); clapLp.reset(); clapLp2.reset();
        hatHp1.reset(); hatHp2.reset(); hatHp3.reset(); hatHp4.reset(); hatLp.reset();
    }

    void setKick (float tuneHz, float decaySeconds) { kTune = tuneHz; kDecay = decaySeconds; }
    void setBassDrive (float d) { bDrive = std::max (1.0f, d); }

    void triggerKick  (float v) { kT = 0.0f; kPhase = 0.0f; kVel = v; }
    void triggerSnare (float v) { sT = 0.0f; sPhase1 = sPhase2 = 0.0f; sVel = v; }
    void triggerClap  (float v) { cT = 0.0f; cVel = v; }
    void triggerHat   (float v) { hT = 0.0f; hVel = v; oT = 1.0e9f; }   // closed hat chokes the open hat
    void triggerOpen  (float v) { oT = 0.0f; oVel = v; }

    // slide = true glides from the note that is still playing instead of retriggering
    void triggerBass (float freq, float lenSeconds, float v, bool slide)
    {
        lenSeconds = std::max (0.05f, lenSeconds);
        if (slide && bActive)
        {
            bTarget = freq; bLen = bT + lenSeconds; bVel = v;
            return;
        }
        bActive = true; bT = 0.0f; bPhase = 0.0f;
        bFreq = bTarget = freq; bLen = lenSeconds; bVel = v;
    }

    DrumFrame process()
    {
        const float dt = 1.0f / sampleRate;
        const float twoPi = 6.28318530718f;
        DrumFrame f;

        // ---- kick: pitch-swept sine + click, saturated ----
        if (kT < kDecay * 8.0f)
        {
            float freq = kTune * (1.0f + 3.5f * std::exp (-kT / 0.04f));
            kPhase += twoPi * freq * dt;
            float body  = std::sin (kPhase) * std::exp (-kT / kDecay);
            float click = noise.next() * std::exp (-kT / 0.0025f) * 0.25f;
            f.kick = std::tanh (1.8f * (body + click)) * 0.9f * kVel;
            kT += dt;
        }

        // ---- snare: two tones + band-passed noise ----
        float sn = 0.0f;
        if (sT < 0.6f)
        {
            sPhase1 += twoPi * 185.0f * dt;
            sPhase2 += twoPi * 330.0f * dt;
            float tone  = std::sin (sPhase1) * std::exp (-sT / 0.07f) * 0.45f
                        + std::sin (sPhase2) * std::exp (-sT / 0.04f) * 0.2f;
            float noisy = snareLp2.lp (snareLp.lp (snareHp.hp (noise.next()))) * std::exp (-sT / 0.11f) * 2.0f;
            sn += (tone + noisy) * sVel;
            sT += dt;
        }

        // ---- clap: filtered noise in three quick bursts plus a tail ----
        if (cT < 0.5f)
        {
            float env = 0.0f;
            for (int k = 0; k < 3; ++k)
            {
                float off = 0.011f * (float) k;
                if (cT >= off) env += std::exp (-(cT - off) / 0.010f);
            }
            env += 0.45f * std::exp (-cT / 0.10f);
            sn += clapLp2.lp (clapLp.lp (clapHp.hp (noise.next()))) * env * 1.5f * cVel;
            cT += dt;
        }
        f.snare = sn;

        // ---- hats: six detuned square oscillators, high-passed (808-style metal) ----
        if (hT < 0.4f || oT < 1.6f)
        {
            static const float hatFreqs[6] = { 263.0f, 400.0f, 421.0f, 474.0f, 587.0f, 845.0f };
            float m = 0.0f;
            for (int k = 0; k < 6; ++k)
            {
                hatPhase[k] += hatFreqs[k] * dt;
                if (hatPhase[k] >= 1.0f) hatPhase[k] -= 1.0f;
                m += (hatPhase[k] < 0.5f) ? 1.0f : -1.0f;
            }
            float metal = hatLp.lp (hatHp4.hp (hatHp3.hp (hatHp2.hp (hatHp1.hp (m * 3.6f)))));
            float h = 0.0f;
            if (hT < 0.4f) { h += metal * std::exp (-hT / 0.028f) * hVel; hT += dt; }
            if (oT < 1.6f) { h += metal * std::exp (-oT / 0.26f)  * oVel; oT += dt; }
            f.hat = h;
        }

        // ---- 808: sine with glide, soft attack, saturation ----
        if (bActive)
        {
            bFreq += (bTarget - bFreq) * (1.0f - std::exp (-dt / 0.045f));
            bPhase += twoPi * bFreq * dt;
            if (bPhase > 1.0e4f) bPhase = std::fmod (bPhase, twoPi);

            float env = std::min (1.0f, bT / 0.004f) * std::exp (-bT / (bLen * 1.2f + 0.05f));
            if (bT > bLen) env *= std::max (0.0f, 1.0f - (bT - bLen) / 0.02f);

            float o = std::tanh (bDrive * std::sin (bPhase)) / std::tanh (bDrive);
            f.bass = o * env * bVel * 0.85f;

            bT += dt;
            if (bT > bLen + 0.02f) bActive = false;
        }
        return f;
    }

private:
    float sampleRate = 44100.0f;
    Noise noise;
    OnePole snareHp, snareLp, snareLp2, clapHp, clapLp, clapLp2, hatHp1, hatHp2, hatHp3, hatHp4, hatLp;

    float kTune = 48.0f, kDecay = 0.28f;
    float kT = 1.0e9f, kPhase = 0.0f, kVel = 0.0f;
    float sT = 1.0e9f, sPhase1 = 0.0f, sPhase2 = 0.0f, sVel = 0.0f;
    float cT = 1.0e9f, cVel = 0.0f;
    float hT = 1.0e9f, hVel = 0.0f, oT = 1.0e9f, oVel = 0.0f;
    float hatPhase[6] = { 0, 0, 0, 0, 0, 0 };
    bool  bActive = false;
    float bT = 0.0f, bPhase = 0.0f, bFreq = 55.0f, bTarget = 55.0f, bLen = 0.2f, bVel = 0.0f;
    float bDrive = 2.5f;
};

// ============================================================================
// Stereo polyphonic additive synth for the chord pad and the lead.
// Each voice is two slightly detuned oscillators, one leaning left and one
// right, followed by a low-pass tone filter.
// ============================================================================
struct SynthConfig
{
    float attack = 0.01f, release = 0.1f, detune = 0.003f;
    float h2 = 0.4f, h3 = 0.2f, h4 = 0.1f;            // harmonic mix
    float amp = 0.12f;
    float vibDepth = 0.0f, vibRate = 5.5f, vibDelay = 0.15f;
};

struct StereoSample { float l = 0.0f, r = 0.0f; };

class SynthBank
{
public:
    void prepare (double sr, const SynthConfig& c)
    {
        sampleRate = (float) sr; cfg = c;
        setCutoff (3000.0f);
        reset();
    }

    void reset()
    {
        for (auto& v : voices) v.active = false;
        fl1.reset(); fl2.reset(); fr1.reset(); fr2.reset();
    }

    void setCutoff (float hz)
    {
        fl1.setCutoff (hz, sampleRate); fl2.setCutoff (hz, sampleRate);
        fr1.setCutoff (hz, sampleRate); fr2.setCutoff (hz, sampleRate);
    }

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

    StereoSample process()
    {
        const float dt = 1.0f / sampleRate;
        const float twoPi = 6.28318530718f;
        float l = 0.0f, r = 0.0f;

        for (auto& v : voices)
        {
            if (! v.active) continue;

            float vib = 1.0f;
            if (cfg.vibDepth > 0.0f && v.t > cfg.vibDelay)
                vib += cfg.vibDepth * std::min (1.0f, (v.t - cfg.vibDelay) / 0.2f)
                                    * std::sin (twoPi * cfg.vibRate * v.t);

            v.p1 += twoPi * v.f * vib * (1.0f + cfg.detune) * dt;
            v.p2 += twoPi * v.f * vib * (1.0f - cfg.detune) * dt;
            if (v.p1 > 6000.0f) v.p1 = std::fmod (v.p1, twoPi);
            if (v.p2 > 6000.0f) v.p2 = std::fmod (v.p2, twoPi);

            float env = std::min (1.0f, v.t / cfg.attack);
            if (v.t > v.len) env *= std::max (0.0f, 1.0f - (v.t - v.len) / cfg.release);

            const float g  = env * v.vel * cfg.amp;
            const float wl = wave (v.p1), wr = wave (v.p2);
            l += (0.75f * wl + 0.25f * wr) * g;
            r += (0.75f * wr + 0.25f * wl) * g;

            v.t += dt;
            if (v.t > v.len + cfg.release) v.active = false;
        }

        StereoSample out;
        out.l = fl2.lp (fl1.lp (l));
        out.r = fr2.lp (fr1.lp (r));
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
    OnePole fl1, fl2, fr1, fr2;
    float sampleRate = 44100.0f;
};
