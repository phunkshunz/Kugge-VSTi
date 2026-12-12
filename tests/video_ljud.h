#pragma once
// Ljudet i KUGGE-videon: en fet bas som KUGGE:s MIDI spelar, trummor på rutnätet och ett eko.
// Ingen JUCE här, så samma ljud kan provlyssnas utan bygget.
#include <cmath>
#include <cstdint>
#include <vector>
#include <algorithm>

static constexpr double kSr = 48000.0, kBpm = 126.0;
static constexpr double kTwoPiD = 6.283185307179586;

// ---------------------------------------------------------------- bas (spelas av KUGGE:s MIDI)
struct Bas
{
    double ph1 = 0, ph2 = 0, phs = 0, hz = 55, malHz = 55;
    float cut01 = 0.4f, vel = 0.8f, amp = 0, ampMal = 0, fenv = 0;
    float z[4] {}, ute = 0;
    bool gate = false;
    static float polyblep (double t, double dt)
    {
        if (t < dt) { t /= dt; return (float) (t + t - t * t - 1.0); }
        if (t > 1.0 - dt) { t = (t - 1.0) / dt; return (float) (t * t + t + t + 1.0); }
        return 0.0f;
    }
    void noteOn (int n, float v) { malHz = 440.0 * std::pow (2.0, (n - 69) / 12.0); if (! gate && amp < 0.05f) hz = malHz; gate = true; vel = v; fenv = 1.0f; }
    void noteOff() { gate = false; }
    float tick()
    {
        hz += (malHz - hz) * 0.02;                              // lite glid, mest rakt
        const double dt1 = hz * 1.006 / kSr, dt2 = hz * 0.994 / kSr;
        ph1 += dt1; if (ph1 >= 1) ph1 -= 1; ph2 += dt2; if (ph2 >= 1) ph2 -= 1;
        phs += hz * 0.5 / kSr; if (phs >= 1) phs -= 1;
        float s1 = (float) (2 * ph1 - 1) - polyblep (ph1, dt1), s2 = (float) (2 * ph2 - 1) - polyblep (ph2, dt2);
        float sub = (float) std::sin (phs * kTwoPiD);
        float x = 0.5f * (s1 + s2) + 0.3f * sub;
        // filter: B-raden (CC74) styr grundläget, C-raden (velocity) hur hårt envelopen slår
        fenv *= 0.99955f;
        const float oct = 1.4f + cut01 * 4.8f + fenv * (1.0f + 2.8f * vel);
        const float fc = std::min (11000.0f, 60.0f * std::pow (2.0f, oct));
        const float g = 1.0f - std::exp (-(float) kTwoPiD * fc / (float) kSr);
        const float res = 3.1f;
        float in = std::tanh (x - res * ute);
        z[0] += g * (in - z[0]); z[1] += g * (z[0] - z[1]); z[2] += g * (z[1] - z[2]); z[3] += g * (z[2] - z[3]);
        ute = z[3];
        ampMal = gate ? 1.0f : 0.0f;
        amp += (ampMal - amp) * (gate ? 0.02f : 0.004f);
        const float y = ute * (1.0f + 0.4f * res);
        // lite parallell distorsion för mellanregistret (hörs i mobilen)
        return (std::tanh (2.0f * y) * 0.75f + std::tanh (7.0f * y) * 0.3f) * amp * (0.65f + 0.35f * vel);
    }
};

// ---------------------------------------------------------------- trummor på rutnätet (för att höra glidet)
struct Trummor
{
    uint32_t rng = 12345;
    float nz() { rng = rng * 1664525u + 1013904223u; return (float) ((rng >> 8) & 0xffff) / 32768.0f - 1.0f; }
    // kick
    double kPh = 0; float kT = 10, kAmp = 0;
    // hihat (öppen på offbeat), shaker på 16-delar
    float hEnv = 0, sEnv = 0, hHp = 0, hLp = 0, sHp = 0;
    float clapEnv = 0, clapT = 10, cLp = 0;
    float duck = 1.0f;
    void kick() { kT = 0; kAmp = 1; duck = 0.0f; }
    void hat() { hEnv = 1; }
    void shaker (float v) { sEnv = v; }
    void clap() { clapEnv = 1; clapT = 0; }
    void tick (float& l, float& r, float& ducka)
    {
        // kick: 150 -> 46 Hz
        kT += (float) (1.0 / kSr);
        const float f = 46.0f + 110.0f * std::exp (-kT * 32.0f);
        kPh += f / kSr; if (kPh >= 1) kPh -= 1;
        kAmp *= 0.99988f;
        const float k = std::tanh (2.2f * (float) std::sin (kPh * kTwoPiD) * kAmp * std::exp (-kT * 2.6f))
                        + 0.25f * nz() * std::exp (-kT * 900.0f);
        // hat
        const float n = nz();
        hHp = 0.75f * (hHp + n - hLp); hLp = n;
        hEnv *= 0.99945f; sEnv *= 0.9985f;
        const float hat = hHp * hEnv * 0.34f;
        sHp += 0.6f * (n - sHp);
        const float shk = (n - sHp) * sEnv * 0.13f;
        // clap
        clapT += (float) (1.0 / kSr); clapEnv *= 0.9992f;
        cLp += 0.35f * (n - cLp);
        const float flutt = (clapT < 0.012f && std::fmod (clapT, 0.004f) < 0.0012f) ? 1.0f : (clapT >= 0.012f ? 1.0f : 0.3f);
        const float cl = (n - cLp) * clapEnv * flutt * 0.22f;
        duck += (1.0f - duck) * 0.00045f;
        ducka = duck;
        l += 0.9f * k + hat * 0.8f + shk * 1.2f + cl;
        r += 0.9f * k + hat * 1.2f + shk * 0.8f + cl;
    }
};


struct Eko
{
    std::vector<float> buf; int n, w = 0, d; float lp = 0, hp = 0;
    explicit Eko (double samples) : n ((int) samples * 2 + 16), d ((int) samples) { buf.assign ((size_t) n, 0.0f); }
    void tick (float in, float& l, float& r)
    {
        const float x = buf[(size_t) ((w - d + n) % n)];
        const float x2 = buf[(size_t) ((w - d - 731 + 2 * n) % n)];
        lp += 0.22f * (x - lp); hp += 0.03f * (lp - hp);
        const float e = lp - hp;                 // bara mellan och topp ekar, inget lerigt bas-eko
        buf[(size_t) w] = in * 0.45f + e * 0.45f;
        w = (w + 1) % n;
        l = 0.24f * e; r = 0.24f * x2;
    }
};
