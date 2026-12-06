#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

// Tiny DSP building blocks shared by the voices and effects.

struct OnePole                      // 6 dB/oct filter: lp() or hp()
{
    float a = 0.1f, z = 0.0f;
    void setCutoff (float fc, float sampleRate)
    {
        fc = std::min (fc, sampleRate * 0.45f);
        a = 1.0f - std::exp (-6.28318530718f * fc / sampleRate);
    }
    float lp (float x) { z += a * (x - z); return z; }
    float hp (float x) { return x - lp (x); }
    void reset() { z = 0.0f; }
};

struct Noise                        // cheap white noise in [-1, 1)
{
    uint32_t s = 22222u;
    float next()
    {
        s = s * 1664525u + 1013904223u;
        return (float) (int32_t) s / 2147483648.0f;
    }
};
