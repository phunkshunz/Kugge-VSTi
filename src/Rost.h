#pragma once

// KUGGE · den inbyggda rösten
//
// En enkel monosynt så att KUGGE låter direkt, även utan en egen synt kopplad.
// Kopplad som i SQ-10-manualens exempel: A styr tonhöjden, B styr filtret, C styr volymen.
// Ingen JUCE här.

#include <algorithm>
#include <cmath>

namespace kugge
{
struct RostParam
{
    float vag = 0.0f;       // 0 = såg, 1 = fyrkant
    float cutoff = 0.45f;   // 0..1
    float reso = 0.35f;     // 0..1
    float bCut = 0.5f;      // hur mycket B flyttar filtret (oktaver per volt)
    float cVol = 0.5f;      // hur mycket C styr volymen
    float vol = 0.7f;
};

class Rost
{
public:
    void prepare (double sampleRate) { sr = sampleRate; ph = 0.0; ic1 = ic2 = 0.0f; env = 0.0f; }

    // pitch = MIDI-tonhöjd (flyttal, så portamento glider mjukt), vB och vC i volt, gate från MULTIPLE TRIG
    float render (const RostParam& p, double pitch, float vB, float vC, bool gate)
    {
        const double hz = 440.0 * std::pow (2.0, (pitch - 69.0) / 12.0);
        ph += hz / sr; ph -= std::floor (ph);
        const double dt = hz / sr;

        // bandbegränsade vågformer (polyBLEP) så att höga toner inte viker
        float saw = (float) (2.0 * ph - 1.0) - blep (ph, dt);
        double ph2 = ph + 0.5; ph2 -= std::floor (ph2);
        float sq = (ph < 0.5 ? 1.0f : -1.0f) + blep (ph, dt) - blep (ph2, dt);
        const float osc = saw * (1.0f - p.vag) + sq * p.vag;

        // envelope: snabb attack, kort release, styrd av gaten
        const float target = gate ? 1.0f : 0.0f;
        const float k = gate ? 1.0f - std::exp (-1.0f / (0.002f * (float) sr)) : 1.0f - std::exp (-1.0f / (0.06f * (float) sr));
        env += k * (target - env);

        // filter: 12 dB lågpass (TPT-SVF) med lite mättnad, cutoff från ratten + B
        const float baseHz = 40.0f * std::pow (400.0f, std::clamp (p.cutoff, 0.0f, 1.0f));
        float fc = baseHz * std::pow (2.0f, vB * p.bCut * 2.0f) * (0.6f + 0.6f * env);
        fc = std::clamp (fc, 20.0f, (float) sr * 0.45f);
        const float g = std::tan (3.14159265f * fc / (float) sr);
        const float res = 0.15f + 0.84f * std::clamp (p.reso, 0.0f, 1.0f);
        const float kk = 2.0f - 2.0f * res;
        const float a1 = 1.0f / (1.0f + g * (g + kk)), a2 = g * a1, a3 = g * a2;
        const float v0 = std::tanh (osc * 1.2f);
        const float v3 = v0 - ic2;
        const float v1 = a1 * ic1 + a2 * v3;
        const float v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.0f * v1 - ic1; ic2 = 2.0f * v2 - ic2;
        const float lp = std::tanh (v2 * 1.1f);

        const float cLevel = 1.0f - p.cVol + p.cVol * std::clamp (vC / 5.0f, 0.0f, 1.0f);
        return lp * env * cLevel * p.vol * 0.6f;
    }

private:
    static float blep (double t, double dt)
    {
        if (t < dt) { t /= dt; return (float) (t + t - t * t - 1.0); }
        if (t > 1.0 - dt) { t = (t - 1.0) / dt; return (float) (t * t + t + t + 1.0); }
        return 0.0f;
    }

    double sr = 48000.0, ph = 0.0;
    float ic1 = 0.0f, ic2 = 0.0f, env = 0.0f;
};
} // namespace kugge
