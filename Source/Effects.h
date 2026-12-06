#pragma once
#include <vector>
#include "Dsp.h"

// Ping-pong delay with a darkened feedback path.
class StereoDelay
{
public:
    void prepare (double sr)
    {
        size = (int) (sr * 2.0) + 8;
        bufL.assign ((size_t) size, 0.0f);
        bufR.assign ((size_t) size, 0.0f);
        dampL.setCutoff (4500.0f, (float) sr);
        dampR.setCutoff (4500.0f, (float) sr);
        dampL.reset(); dampR.reset();
        wi = 0;
    }

    void process (float inL, float inR, int delaySamples, float feedback, float& outL, float& outR)
    {
        delaySamples = std::max (1, std::min (size - 2, delaySamples));
        int ri = wi - delaySamples;
        if (ri < 0) ri += size;
        const float dl = bufL[(size_t) ri], dr = bufR[(size_t) ri];
        bufL[(size_t) wi] = inL + dampL.lp (dr) * feedback;     // cross-feed = ping-pong
        bufR[(size_t) wi] = inR + dampR.lp (dl) * feedback;
        if (++wi >= size) wi = 0;
        outL = dl; outR = dr;
    }

private:
    std::vector<float> bufL, bufR;
    OnePole dampL, dampR;
    int size = 4, wi = 0;
};

// Sidechain-style pump: every kick briefly ducks the chords, lead and bass.
struct Ducker
{
    float t = 10.0f, dt = 1.0f / 44100.0f;
    void prepare (double sr) { dt = 1.0f / (float) sr; t = 10.0f; }
    void trigger() { t = 0.0f; }
    float next (float amount)
    {
        const float g = 1.0f - amount * (1.0f - std::exp (-t / 0.004f)) * std::exp (-t / 0.17f);
        t = std::min (t + dt, 5.0f);
        return g;
    }
};
