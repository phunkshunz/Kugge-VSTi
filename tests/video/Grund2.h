// GRUND 2 - MASKINHALLEN / Phunkshunz AUDIO
// Technons låga ände i en maskin: KICK, BAS och RUMBLE som delar på basen och aldrig krockar,
// och en BASGÅNG som spelar sig själv (rullande, galopp, offbeat, micro, dub, syra, drön).
// Ren C++ utan JUCE, så att motorn kan testas fristående.
#pragma once
#include <array>
#include <cmath>
#include <cstdint>
#include <algorithm>
#include <vector>

namespace grund2
{
constexpr float kPi = 3.14159265358979f, kTwoPi = 6.28318530717959f;
inline float clamp01 (float x) { return x < 0.f ? 0.f : (x > 1.f ? 1.f : x); }
inline float midiHz (float n) { return 440.f * std::exp2 ((n - 69.f) / 12.f); }
inline uint32_t hash32 (uint32_t a, uint32_t b = 0, uint32_t c = 0)
{
    uint32_t x = a * 0x9E3779B1u ^ (b + 0x7F4A7C15u) * 0x85EBCA6Bu ^ (c + 0x165667B1u) * 0xC2B2AE35u;
    x ^= x >> 16; x *= 0x7feb352dU; x ^= x >> 15; x *= 0x846ca68bU; x ^= x >> 16;
    return x;
}
inline float rand01 (uint32_t a, uint32_t b = 0, uint32_t c = 0) { return float (hash32 (a, b, c) & 0xFFFFFF) / 16777216.f; }

struct SVF
{
    float ic1 = 0, ic2 = 0;
    void reset() { ic1 = ic2 = 0; }
    // g = tan(pi fc / fs), k = 1/Q (2 = inget, nära 0 = självsvängning)
    inline void run (float x, float g, float k, float& lp, float& bp, float& hp)
    {
        const float a1 = 1.f / (1.f + g * (g + k)), a2 = g * a1, a3 = g * a2;
        const float v3 = x - ic2, v1 = a1 * ic1 + a2 * v3, v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.f * v1 - ic1; ic2 = 2.f * v2 - ic2;
        lp = v2; bp = v1; hp = x - k * v1 - v2;
    }
};

inline float polyBlep (float t, float dt)
{
    if (t < dt) { t /= dt; return t + t - t * t - 1.f; }
    if (t > 1.f - dt) { t = (t - 1.f) / dt; return t * t + t + t + 1.f; }
    return 0.f;
}

//==============================================================================
enum KickType { KPunch = 0, KDjup, KHard, KSonder, KMjuk, KickTypeCount };
enum BassType { BSub = 0, BMicro, BGummi, BReese, BFm, BDub, BSyra, BassTypeCount };
enum Style    { SRull = 0, SGalopp, SOffbeat, SMicro, SDubb, SSyra, SDron, StyleCount };
enum KickPat  { KP44 = 0, KP44Spok, KPBruten, KPHalv, KPAv, KickPatCount };
enum Scale    { ScMoll = 0, ScFrygisk, ScDorisk, ScPenta, ScFast, ScaleCount };

inline const std::vector<int>& scaleSteps (int s)
{
    static const std::vector<int> sc[ScaleCount] = {
        { 0, 2, 3, 5, 7, 8, 10 }, { 0, 1, 3, 5, 7, 8, 10 }, { 0, 2, 3, 5, 7, 9, 10 }, { 0, 3, 5, 7, 10 }, { 0, 7 } };
    return sc[std::clamp (s, 0, ScaleCount - 1)];
}

struct Params
{
    // KICK
    bool  kickOn = true;
    int   kickType = KPunch, kickPat = KP44;
    float kickTune = 0.f;        // halvtoner från tonarten (vikt till 40-64 Hz)
    float kickLen = 0.45f, kickClick = 0.45f, kickDrive = 0.25f, kickLevel = 0.85f;
    // BAS
    int   bassType = BMicro, bassOct = -1;    // LÄGE -2..+1: fyra register, basens grundton viks alltid in i registret
    float bassLen = 0.35f, bassTone = 0.45f, bassDrive = 0.2f, bassGlide = 0.f, bassLevel = 0.75f;
    // ENVELOPE (2.2): ENV på = ATTACK, LÄNGD (fall), SUSTAIN och RELEASE styr volymen. Av = motorns egen form.
    bool  bassEnvOn = false;
    float bassAtk = 0.f, bassSus = 0.6f, bassRel = 0.25f;
    // SAMSPEL
    float klister = 0.6f;        // hur mycket basen viker undan för kicken
    // RUMBLE
    float rumble = 0.f, rumbleLen = 0.5f, rumbleTone = 0.4f, rumbleDrive = 0.4f;
    bool  rumbleGhost = false;   // UTAN KICK (2.2): kicken tystas men matar fortfarande rumblen (och KLISTER)
    // BASGÅNG
    bool  seqOn = true;
    int   key = 9, scale = ScMoll, style = SRull;
    float density = 0.6f, variation = 0.3f, swing = 0.f;
    uint32_t seed = 1;
    float outputDb = 0.f;
};

//==============================================================================
// Ett steg i basgången
struct Step { bool on = false; int degree = 0, oct = 0; bool acc = false, slide = false; float len = 0.5f; };
struct Pattern { std::array<Step, 16> s {}; };

// BASGÅNGEN: mönstret byggs ur stil, täthet och frö. Samma inställningar ger alltid samma gång.
inline Pattern makePattern (int style, float density, uint32_t seed)
{
    Pattern p;
    auto r = [&] (int k, int salt) { return rand01 (seed, (uint32_t) (k + 101 * salt), (uint32_t) style); };
    const int ns = (int) scaleSteps (ScMoll).size();
    (void) ns;
    for (int k = 0; k < 16; ++k)
    {
        auto& st = p.s[(size_t) k];
        const int inBeat = k % 4;          // 0 = kickens plats
        switch (style)
        {
            case SRull:     // rullande: tre sextondelar efter varje kick (. x x x), glesare = (. . x x)
                st.on = inBeat != 0 && (inBeat >= 2 || density > 0.55f);
                st.degree = r (k, 1) < 0.82f ? 0 : (r (k, 2) < 0.5f ? 4 : 2);
                st.oct = (inBeat == 3 && r (k, 3) < density * 0.35f) ? 1 : 0;
                st.len = 0.55f; st.acc = inBeat == 2;
                break;
            case SGalopp:   // galopp: (. . x x) med betoning på sista
                st.on = inBeat >= 2 || (inBeat == 1 && r (k, 4) < density * 0.4f);
                st.degree = inBeat == 3 && r (k, 5) < 0.3f ? 4 : 0;
                st.acc = inBeat == 3; st.len = 0.5f;
                break;
            case SOffbeat:  // offbeat: mellan kickarna
                st.on = inBeat == 2 || (inBeat == 3 && r (k, 6) < density * 0.3f);
                st.degree = r (k, 7) < 0.85f ? 0 : 4;
                st.len = 0.8f; st.acc = inBeat == 2;
                break;
            case SMicro:    // micro: glesa korta studsar, aldrig på kicken, små tonsteg
            {
                const int hits = 4 + (int) (density * 5.f);
                const int rot = (int) (r (0, 8) * 16.f);
                const int e = (k + rot) % 16;
                st.on = ((e * hits) % 16) < hits && inBeat != 0;
                const float q = r (k, 9);
                st.degree = q < 0.55f ? 0 : (q < 0.75f ? 2 : (q < 0.9f ? 4 : 6));
                st.oct = r (k, 10) < 0.15f ? 1 : 0;
                st.len = 0.25f; st.acc = r (k, 11) < 0.3f;
                break;
            }
            case SDubb:     // dub: långa toner på offbeat varannan fjärdedel, mollsjua
                st.on = (k == 2 || k == 10) || (density > 0.6f && (k == 6 || k == 14));
                st.degree = (k == 10 && r (k, 12) < 0.5f) ? 6 : (k == 14 ? 4 : 0);
                st.len = 1.8f; st.acc = false;
                break;
            case SSyra:     // syra: sextondelar med glid och accenter, skalan vandrar
                st.on = r (k, 13) < 0.35f + 0.55f * density && inBeat != 0;
                st.degree = (int) (r (k, 14) * 5.f);
                st.oct = r (k, 15) < 0.25f ? 1 : 0;
                st.slide = r (k, 16) < 0.3f; st.acc = r (k, 17) < 0.35f;
                st.len = st.slide ? 1.05f : 0.5f;
                break;
            default:        // drön: en lång ton per takt (plus en till om tätare)
                st.on = k == 2 || (density > 0.6f && k == 10);
                st.degree = 0; st.len = k == 2 && density <= 0.6f ? 3.6f : 1.9f;
                break;
        }
    }
    return p;
}

// Variation: varje takt ändras gången lite (deterministiskt per takt), var fjärde takt en liten fill
inline Pattern varied (const Pattern& base, int style, float variation, uint32_t seed, long bar)
{
    if (variation < 0.01f) return base;
    Pattern p = base;
    const bool fill = (bar % 4) == 3 && variation > 0.25f;
    for (int k = 0; k < 16; ++k)
    {
        auto& st = p.s[(size_t) k];
        const float q = rand01 (seed ^ 0x51u, (uint32_t) bar, (uint32_t) k);
        if (q < variation * 0.18f && k % 4 != 0) st.on = ! st.on;
        else if (q < variation * 0.32f && st.on) st.degree = (st.degree + (q < variation * 0.25f ? 2 : 4)) % 7;
        else if (q < variation * 0.40f && st.on && style != SDron) st.oct = st.oct == 0 ? 1 : 0;
        if (fill && k >= 12 && k % 4 != 0 && q < 0.5f + variation * 0.4f) { st.on = true; st.len = std::min (st.len, 0.45f); }
    }
    return p;
}

inline bool kickAt (int pat, int k, long bar)
{
    switch (pat)
    {
        case KP44:     return k % 4 == 0;
        case KP44Spok: return k % 4 == 0 || (k == 14 && (bar & 1) == 1);
        case KPBruten: return k == 0 || k == 6 || k == 10 || (k == 13 && (bar & 1) == 0);
        case KPHalv:   return k == 0 || k == 8;
        default:       return false;
    }
}

//==============================================================================
// KICK: sinus med pitchfall, kropp, klick och drive
// EGET LJUD: ett inläst sampel (mono). rootHz = grundtonen som hittades, 0 = okänd.
struct SampleBuf
{
    std::vector<float> data;
    float srcRate = 48000.f;
    float rootHz = 0.f;
};

// 4-punkts Hermite: mjuk uppspelning i annan tonhöjd
inline float sampleAt (const SampleBuf& b, double pos)
{
    const int n = (int) b.data.size();
    const int i = (int) pos;
    if (i < 0 || i >= n) return 0.f;
    const float f = (float) (pos - i);
    auto at = [&] (int k) { return k < 0 || k >= n ? 0.f : b.data[(size_t) k]; };
    const float xm = at (i - 1), x0 = at (i), x1 = at (i + 1), x2 = at (i + 2);
    const float c1 = 0.5f * (x1 - xm), c2 = xm - 2.5f * x0 + 2.f * x1 - 0.5f * x2, c3 = 0.5f * (x2 - xm) + 1.5f * (x0 - x1);
    return ((c3 * f + c2) * f + c1) * f + x0;
}

// Hittar grundtonen (autokorrelation) mellan fromS och toS sekunder, mellan loHz och hiHz. 0 = hittade ingen säker ton.
inline float detectRootHz (const std::vector<float>& x, float sr, float fromS, float toS, float loHz, float hiHz)
{
    // lågpass och ner till ca 4 kHz
    const int dec = std::max (1, (int) (sr / 4000.f));
    const float r = sr / (float) dec;
    std::vector<float> y;
    float a = 0.f, b2 = 0.f;
    const float k = 1.f - std::exp (-kTwoPi * 400.f / sr);
    const int s0 = (int) (fromS * sr), s1 = std::min ((int) x.size(), (int) (toS * sr));
    for (int i = 0; i < s1; ++i)
    {
        a += (x[(size_t) i] - a) * k; b2 += (a - b2) * k;
        if (i >= s0 && (i - s0) % dec == 0) y.push_back (b2);
    }
    const int n = (int) y.size();
    const int lagLo = (int) (r / hiHz), lagHi = (int) (r / loHz);
    if (n < lagHi * 2 + 8) return 0.f;
    double e0 = 0; for (float v : y) e0 += (double) v * v;
    if (e0 < 1e-9) return 0.f;
    int best = -1; double bestC = 0;
    std::vector<double> c ((size_t) lagHi + 2, 0.0);
    for (int L = lagLo; L <= lagHi + 1; ++L)
    {
        double s = 0, ea = 0, eb = 0;
        for (int i = 0; i + L < n; ++i) { s += (double) y[(size_t) i] * y[(size_t) (i + L)]; ea += (double) y[(size_t) i] * y[(size_t) i]; eb += (double) y[(size_t) (i + L)] * y[(size_t) (i + L)]; }
        c[(size_t) L] = s / std::sqrt (std::max (1e-12, ea * eb));
    }
    // första tydliga toppen (undviker oktavfel uppåt i lag)
    double mx = 0; for (int L = lagLo; L <= lagHi; ++L) mx = std::max (mx, c[(size_t) L]);
    for (int L = std::max (lagLo, 1); L <= lagHi; ++L)
        if (c[(size_t) L] >= 0.85 * mx && c[(size_t) L] >= c[(size_t) L - 1] && c[(size_t) L] >= c[(size_t) L + 1]) { best = L; bestC = c[(size_t) L]; break; }
    if (best < 0 || bestC < 0.6) return 0.f;
    // parabel för bråkdelen
    const double ym = c[(size_t) best - 1], y0 = c[(size_t) best], yp = c[(size_t) best + 1];
    const double den = ym - 2 * y0 + yp;
    const double off = std::abs (den) > 1e-12 ? 0.5 * (ym - yp) / den : 0.0;
    return (float) (r / ((double) best + std::clamp (off, -0.5, 0.5)));
}

class Kick
{
public:
    void prepare (float sampleRate) { fs = sampleRate; reset(); }
    void reset() { active = false; ph = 0; t = 0; clickF.reset(); }
    void setSample (const SampleBuf* s) { smp = s; }
    void trigger (float hz, float vel, const Params& p)
    {
        if (smp != nullptr && ! smp->data.empty())
        {
            // EGEN KICK: stäms efter tonarten om grundtonen hittades, annars flyttar TON den i halvtoner
            float ratio = std::exp2 (p.kickTune / 12.f);
            if (smp->rootHz > 0.f)
            {
                ratio = hz / smp->rootHz;
                while (ratio > 1.4142f) ratio *= 0.5f;
                while (ratio < 0.7071f) ratio *= 2.f;
            }
            if (active && usingSmp == smp) { xPos = sPos; xRate = sRate; xGain = amp * v * level; xStep = xGain / (0.004f * fs); }
            sRate = (double) smp->srcRate / fs * ratio; sPos = 0.0; usingSmp = smp;
            sLen = (int) (fs * (0.08f + 1.3f * p.kickLen * p.kickLen + (p.kickLen > 0.98f ? 30.f : 0.f)));
            sFade = (int) (0.03f * fs);
            v = vel; t = 0; active = true; amp = 1.f; sEnv = 0.f;
            click = p.kickClick; drive = p.kickDrive; level = p.kickLevel; type = -1;
            return;
        }
        usingSmp = nullptr;
        base = hz; v = vel; type = std::clamp (p.kickType, 0, KickTypeCount - 1);
        ph = 0.f; t = 0; active = true; bph = 0.f; bodyF.reset();
        bodyG = std::tan (kPi * 380.f / fs);
        static const float drop[KickTypeCount] = { 5.f, 2.6f, 7.f, 6.f, 1.8f };
        static const float tau[KickTypeCount]  = { 0.010f, 0.022f, 0.007f, 0.009f, 0.030f };
        static const float lenS[KickTypeCount] = { 0.38f, 0.75f, 0.30f, 0.42f, 0.60f };
        dropAmt = drop[type]; dropTau = tau[type];
        const float len = lenS[type] * (0.35f + 1.6f * p.kickLen);
        hold = (int) (fs * len * 0.25f);
        decK = std::exp (-6.9f / (fs * len * 0.75f));
        amp = 1.f;
        click = p.kickClick; drive = p.kickDrive; level = p.kickLevel;
    }
    bool isActive() const { return active; }
    float envNow() const { return active ? (usingSmp != nullptr ? sEnv : amp) : 0.f; }
    float lengthLeft() const { return active ? amp : 0.f; }

    inline float process()
    {
        if (! active) return 0.f;
        if (usingSmp != nullptr) return processSample();
        const float s = (float) t / fs;
        const float f = base * (1.f + dropAmt * std::exp (-s / dropTau));
        ph += f / fs; ph -= std::floor (ph);
        float y = std::sin (kTwoPi * ph);
        if (type == KDjup || type == KMjuk) y += 0.08f * std::sin (2.f * kTwoPi * ph);
        // klick: kort brus genom ett bandpass + en impuls, första 3 ms
        if (t < (int) (0.003f * fs))
        {
            rng = rng * 1664525u + 1013904223u;
            const float n = float (rng >> 8) * (1.f / 8388608.f) - 1.f;
            float lp, bp, hp;
            clickF.run (n, std::tan (kPi * std::min (0.4f * fs, 3500.f + 4000.f * click) / fs), 0.9f, lp, bp, hp);
            y += (bp * 1.6f + (t < 3 ? 0.8f : 0.f)) * click * (1.f - (float) t / (0.003f * fs));
        }
        // 2.2 KROPP: övertoner 150-600 Hz ur en parallell mättning, så att kicken hörs och trycker även utan sub
        {
            float lp, bp, hp;
            bodyF.run (std::tanh (3.f * y) - y, bodyG, 1.5f, lp, bp, hp);
            y += bp * (1.1f + 0.6f * drive);
        }
        // 2.2 BEATER: kort tonsvep 3,2 kHz -> 0,9 kHz de första 6 ms, som en riktig trumskinnsträff
        if (t < (int) (0.006f * fs))
        {
            const float bf = 900.f + 2300.f * std::exp (-s / 0.0022f);
            bph += bf / fs; bph -= std::floor (bph);
            y += std::sin (kTwoPi * bph) * std::exp (-s / 0.0016f) * 0.35f * click;
        }
        if (t > hold) amp *= decK;
        ++t;
        const float d = 1.f + 5.f * drive + (type == KHard ? 1.5f : 0.f) + (type == KSonder ? 7.f : 0.f);
        y = std::tanh (y * d * (type == KSonder ? 1.f + 0.3f * y : 1.f)) / std::tanh (d);
        if (type == KSonder) y = std::clamp (y * 1.25f, -0.92f, 0.92f);
        if (amp < 1.0e-4f) active = false;
        return y * amp * v * level;
    }

private:
    inline float processSample()
    {
        const auto& b = *usingSmp;
        float y = sampleAt (b, sPos);
        sPos += sRate;
        // KLICK: anslaget förstärks eller dämpas de första 4 ms
        const int cl = (int) (0.004f * fs);
        if (t < cl) y *= 1.f + (click - 0.45f) * 2.2f * (1.f - (float) t / (float) cl);
        // LÄNGD: klipps mjukt
        if (t > sLen) amp = std::max (0.f, 1.f - (float) (t - sLen) / (float) sFade);
        ++t;
        const float d = 1.f + 5.f * drive;
        y = std::tanh (y * d) / std::tanh (d);
        sEnv = std::max (std::min (1.f, std::abs (y) * 1.4f), sEnv * 0.9995f);
        float tl = 0.f;
        if (xGain > 0.f) { tl = sampleAt (b, xPos) * xGain; xPos += xRate; xGain = std::max (0.f, xGain - xStep); }
        if (amp <= 0.f || sPos >= (double) b.data.size()) active = false;
        return y * amp * v * level + tl;
    }

    const SampleBuf* smp = nullptr;
    const SampleBuf* usingSmp = nullptr;
    double sPos = 0.0, sRate = 1.0, xPos = 0.0, xRate = 1.0;
    float xGain = 0.f, xStep = 0.f;
    int sLen = 0, sFade = 1;
    float sEnv = 0.f;
    float fs = 48000.f, base = 50.f, v = 1.f, ph = 0.f, dropAmt = 4.f, dropTau = 0.01f, amp = 0.f, decK = 0.999f;
    float click = 0.5f, drive = 0.2f, level = 0.85f;
    int t = 0, hold = 0, type = 0;
    bool active = false;
    uint32_t rng = 0x1234567u;
    SVF clickF, bodyF;
    float bph = 0.f, bodyG = 0.02f;
};

//==============================================================================
// BAS: en mono-röst, sju motorer
class Bass
{
public:
    void prepare (float sampleRate) { fs = sampleRate; reset(); }
    void reset() { active = false; amp = 0; for (auto& p : ph) p = 0; f1.reset(); f2.reset(); lad.fill (0.f); }

    void noteOn (float midi, float vel, bool slide, float gateSec, const Params& p)
    {
        const float hz = midiHz (midi);
        if (slide && active && amp > 0.01f) { target = hz; glideK = 1.f - std::exp (-1.f / (0.06f * fs)); gate = (int) (gateSec * fs); return; }
        type = std::clamp (p.bassType, 0, BassTypeCount - 1);
        usingSmp = smp != nullptr && ! smp->data.empty() ? smp : nullptr;
        if (usingSmp != nullptr)
        {
            // föregående ton tonar ut på 5 ms i stället för att klippas (inget klick)
            if (active && amp > 1.0e-3f) { xPos = sPos; xRate = sRateNow; xGain = amp * v; xStep = xGain / (0.005f * fs); }
            sPos = 0.0; f1.reset(); amp = 0.f;
        }
        cur = target = hz;
        const float g = p.bassGlide;
        glideK = g > 0.01f && active ? 1.f - std::exp (-1.f / ((0.01f + 0.2f * g) * fs)) : 1.f;
        if (! (g > 0.01f && active)) cur = hz;
        v = vel; gate = (int) (gateSec * fs);
        amp = active ? amp : 0.f;
        t = 0; active = true; fenv = 1.f; envStage = 0;
        static const float lenS[BassTypeCount] = { 0.9f, 0.22f, 0.35f, 1.2f, 0.45f, 1.4f, 0.4f };
        const float len = (usingSmp != nullptr ? 0.6f : lenS[type]) * (0.25f + 2.2f * p.bassLen * p.bassLen + 0.1f);
        decK = std::exp (-6.9f / (fs * len));
        fdecK = std::exp (-6.9f / (fs * len * (type == BSyra ? 0.45f : 0.35f)));
        if (type == BMicro || type == BFm) { ph[0] = 0.f; ph[1] = 0.f; }   // fasen nollställs: samma slag varje gång
    }
    void noteOff() { gate = 0; }
    bool isActive() const { return active; }
    void setSample (const SampleBuf* s) { smp = s; }

    inline float process (const Params& p)
    {
        if (! active) return 0.f;
        cur += (target - cur) * glideK;
        const float s = (float) t / fs;
        ++t;
        // amplitud: snabb attack, håll medan gaten är öppen (långa motorer), sedan fall
        if (p.bassEnvOn)
        {
            // ENV: attack -> fall (LÄNGD) till SUSTAIN medan tonen hålls -> release
            const float aS = 0.0008f + 0.35f * p.bassAtk * p.bassAtk;
            const float rS = 0.008f + 1.2f * p.bassRel * p.bassRel;
            if (gate <= 0 && envStage < 3) envStage = 3;
            if (envStage == 0) { amp += (1.08f - amp) * (1.f - std::exp (-1.f / (aS * fs))); if (amp >= 1.f) { amp = 1.f; envStage = 1; } }
            else if (envStage == 1) amp = p.bassSus + (amp - p.bassSus) * decK;
            else if (envStage == 3) amp *= std::exp (-6.9f / (rS * fs));
            if (gate > 0) --gate;
        }
        else
        {
        const bool sustains = usingSmp != nullptr || type == BSub || type == BReese || type == BDub;
        const float atk = 1.f - std::exp (-1.f / ((type == BDub ? 0.006f : 0.0015f) * fs));
        if (t < (int) (0.004f * fs)) amp += (1.f - amp) * atk;
        else if (! (sustains && gate > 0)) amp *= decK;
        if (gate > 0) --gate;
        else if (sustains) amp *= 0.9993f;
        }
        fenv *= fdecK;
        float y = 0.f;
        const float tone = p.bassTone;
        if (usingSmp != nullptr)
        {
            // EGEN BAS: samplet spelas i basgångens ton (grundtonen som hittades, annars som C2)
            const auto& b = *usingSmp;
            const float root = b.rootHz > 0.f ? b.rootHz : 65.406f;
            y = sampleAt (b, sPos);
            sRateNow = (double) b.srcRate / fs * (cur / root);
            sPos += sRateNow;
            tail = 0.f;
            if (xGain > 0.f) { tail = sampleAt (b, xPos) * xGain; xPos += xRate; xGain = std::max (0.f, xGain - xStep); }
            if (sPos >= (double) b.data.size()) { active = false; return tail; }
            float lp, bp, hp;   // TON: lågpass från mörkt till öppet
            f1.run (y, std::tan (kPi * std::min (0.45f * fs, 120.f * std::exp2 (7.f * tone)) / fs), 1.3f, lp, bp, hp);
            y = tone > 0.97f ? y : lp;
        }
        else switch (type)
        {
            case BSub: {
                ph[0] += cur / fs; ph[0] -= std::floor (ph[0]);
                const float tri = 4.f * std::abs (ph[0] - 0.5f) - 1.f;
                y = std::sin (kTwoPi * ph[0]) * (1.f - 0.4f * tone) + tri * 0.4f * tone;
                y += 0.12f * std::sin (2.f * kTwoPi * ph[0]);   // 2.2: en svag andra överton, så att suben hörs i små högtalare
                break; }
            case BMicro: {   // Minimal-studs: gummisnodd i tonhöjden, kort, med ett trä-klick
                const float f = cur * (1.f + 0.6f * std::exp (-s / 0.008f));
                ph[0] += f / fs; ph[0] -= std::floor (ph[0]);
                const float tri = 4.f * std::abs (ph[0] - 0.5f) - 1.f;
                y = std::sin (kTwoPi * ph[0]) * 0.7f + tri * 0.3f;
                float lp, bp, hp;
                f1.run (y, std::tan (kPi * std::min (0.45f * fs, 150.f + (500.f + 3000.f * tone) * fenv) / fs), 0.5f, lp, bp, hp);
                y = lp * 0.8f + bp * 0.5f;
                break; }
            case BGummi: {   // gummi: fyrkant genom resonant lågpass med fall i tonen
                const float f = cur * (1.f + 0.25f * std::exp (-s / 0.02f));
                const float dt = std::min (0.45f, f / fs);
                float t2 = ph[0] + 0.5f; if (t2 >= 1.f) t2 -= 1.f;
                float sq = (ph[0] < 0.5f ? 1.f : -1.f) + polyBlep (ph[0], dt) - polyBlep (t2, dt);
                ph[0] += dt; if (ph[0] >= 1.f) ph[0] -= 1.f;
                float lp, bp, hp;
                f1.run (sq * 0.6f, std::tan (kPi * std::min (0.45f * fs, 80.f + (300.f + 2500.f * tone) * fenv) / fs), 0.25f, lp, bp, hp);
                y = lp + 0.3f * std::sin (kTwoPi * ph[0]);
                break; }
            case BReese: {   // reese: två sågar som svävar mot varandra, sub under
                float sw = 0.f;
                for (int i = 0; i < 2; ++i)
                {
                    const float f = cur * (i == 0 ? 0.996f : 1.0045f);
                    const float dt = std::min (0.45f, f / fs);
                    sw += 2.f * ph[(size_t) i] - 1.f - polyBlep (ph[(size_t) i], dt);
                    ph[(size_t) i] += dt; if (ph[(size_t) i] >= 1.f) ph[(size_t) i] -= 1.f;
                }
                ph[2] += cur / fs; ph[2] -= std::floor (ph[2]);
                float lp, bp, hp;
                f1.run (sw * 0.35f, std::tan (kPi * std::min (0.45f * fs, 120.f + 1600.f * tone * tone) / fs), 0.9f, lp, bp, hp);
                y = lp + 0.55f * std::sin (kTwoPi * ph[2]);
                break; }
            case BFm: {      // FM: två operatorer, indexet faller med envelopen
                ph[1] += cur * 2.f / fs; ph[1] -= std::floor (ph[1]);
                ph[0] += cur / fs; ph[0] -= std::floor (ph[0]);
                y = std::sin (kTwoPi * ph[0] + (0.4f + 3.5f * tone) * fenv * std::sin (kTwoPi * ph[1]));
                break; }
            case BDub: {     // dub: mjuk såg genom ett stängt filter, lätt svävning
                float sw = 0.f;
                for (int i = 0; i < 2; ++i)
                {
                    const float f = cur * (i == 0 ? 1.f : 1.003f);
                    const float dt = std::min (0.45f, f / fs);
                    sw += 2.f * ph[(size_t) i] - 1.f - polyBlep (ph[(size_t) i], dt);
                    ph[(size_t) i] += dt; if (ph[(size_t) i] >= 1.f) ph[(size_t) i] -= 1.f;
                }
                float lp, bp, hp;
                f1.run (sw * 0.4f, std::tan (kPi * std::min (0.45f * fs, 90.f + (200.f + 900.f * tone) * (0.4f + 0.6f * fenv)) / fs), 1.2f, lp, bp, hp);
                f2.run (lp, std::tan (kPi * std::min (0.45f * fs, 400.f + 1200.f * tone) / fs), 1.4f, lp, bp, hp);
                y = lp * 1.2f;
                break; }
            default: {       // syra: såg genom en fyrpolig stege med resonans och envelope
                const float dt = std::min (0.45f, cur / fs);
                const float saw = 2.f * ph[0] - 1.f - polyBlep (ph[0], dt);
                ph[0] += dt; if (ph[0] >= 1.f) ph[0] -= 1.f;
                const float fc = std::min (0.42f * fs, 60.f + (250.f + 4500.f * tone * tone) * (0.25f + 0.75f * fenv));
                const float g = std::tan (kPi * fc / fs), G = g / (1.f + g);
                const float res = 3.2f;
                float x = std::tanh (saw * 0.8f - res * lad[3]);
                for (int i = 0; i < 4; ++i) { const float vv = (x - lad[(size_t) i]) * G; const float o = vv + lad[(size_t) i]; lad[(size_t) i] = o + vv; x = o; }
                y = x * 1.6f;
                break; }
        }
        const float d = 1.f + 6.f * p.bassDrive;
        y = std::tanh (y * d) / std::tanh (d);
        if (amp < 1.0e-4f && t > (int) (0.01f * fs)) active = false;
        if (usingSmp != nullptr) return y * amp * v + tail;
        return y * amp * v;
    }

private:
    float fs = 48000.f, cur = 55.f, target = 55.f, glideK = 1.f, v = 1.f, amp = 0.f, decK = 0.999f, fenv = 0.f, fdecK = 0.999f;
    int t = 0, gate = 0, type = BMicro, envStage = 0;
    bool active = false;
    std::array<float, 3> ph {};
    std::array<float, 4> lad {};
    SVF f1, f2;
    const SampleBuf* smp = nullptr;
    const SampleBuf* usingSmp = nullptr;
    double sPos = 0.0, sRateNow = 1.0, xPos = 0.0, xRate = 1.0;
    float xGain = 0.f, xStep = 0.f, tail = 0.f;
};

//==============================================================================
// RUMBLE: kicken skickas genom ett mörkt rum, körs sönder, filtreras och viker undan för nästa kick
class Rumble
{
public:
    void prepare (float sampleRate)
    {
        fs = sampleRate;
        static const float combMs[4] = { 29.7f, 37.1f, 41.1f, 43.7f }, apMs[2] = { 5.0f, 1.7f };
        for (int i = 0; i < 4; ++i) comb[(size_t) i].assign ((size_t) (combMs[i] * 0.001f * fs) + 1, 0.f);
        for (int i = 0; i < 2; ++i) ap[(size_t) i].assign ((size_t) (apMs[i] * 0.001f * fs) + 1, 0.f);
        reset();
    }
    void reset()
    {
        for (auto& c : comb) std::fill (c.begin(), c.end(), 0.f);
        for (auto& a : ap) std::fill (a.begin(), a.end(), 0.f);
        ci.fill (0); ai.fill (0); clp.fill (0.f); lp1.reset(); lp2.reset(); hp.reset(); duck = 1.f;
    }
    void kickHit() { duck = 0.f; }

    inline float process (float kickIn, const Params& p)
    {
        if (p.rumble < 0.001f) { duck = 1.f; return 0.f; }
        const float fb = 0.80f + 0.18f * p.rumbleLen;
        const float damp = 0.35f;
        float s = 0.f;
        for (int i = 0; i < 4; ++i)
        {
            auto& b = comb[(size_t) i];
            const float o = b[(size_t) ci[(size_t) i]];
            clp[(size_t) i] += (o - clp[(size_t) i]) * damp;
            b[(size_t) ci[(size_t) i]] = kickIn + clp[(size_t) i] * fb;
            ci[(size_t) i] = (ci[(size_t) i] + 1) % (int) b.size();
            s += o;
        }
        s *= 0.25f;
        for (int i = 0; i < 2; ++i)
        {
            auto& b = ap[(size_t) i];
            const float o = b[(size_t) ai[(size_t) i]];
            const float in = s + o * 0.5f;
            b[(size_t) ai[(size_t) i]] = in;
            ai[(size_t) i] = (ai[(size_t) i] + 1) % (int) b.size();
            s = o - in * 0.5f;
        }
        // sönderkörning och mörkt filter: rumble ligger under 60-260 Hz
        const float d = 1.f + 9.f * p.rumbleDrive;
        s = std::tanh (s * d * 2.f) / std::tanh (d);
        const float fc = 60.f + 200.f * p.rumbleTone;
        float l, b, h;
        lp1.run (s, std::tan (kPi * fc / fs), 1.2f, l, b, h);
        lp2.run (l, std::tan (kPi * fc / fs), 1.2f, l, b, h);
        hp.run (l, std::tan (kPi * 32.f / fs), 1.3f, b, b, h);
        // pumpen: rumble trycks undan vid varje kick och växer upp till nästa
        duck += (1.f - duck) * (1.f / (0.11f * fs));
        return h * p.rumble * 0.75f * duck * duck;
    }

private:
    float fs = 48000.f, duck = 1.f;
    std::array<std::vector<float>, 4> comb;
    std::array<std::vector<float>, 2> ap;
    std::array<int, 4> ci {};
    std::array<int, 2> ai {};
    std::array<float, 4> clp {};
    SVF lp1, lp2, hp;
};

//==============================================================================
// Hela maskinen: sekvenserare + kick + bas + rumble + samspel
class Engine
{
public:
    void prepare (double sampleRate)
    {
        fs = (float) sampleRate;
        kick.prepare (fs); bass.prepare (fs); rumble.prepare (fs);
        reset();
    }
    void reset()
    {
        kick.reset(); bass.reset(); rumble.reset();
        lastStep = navStep = -1; duckEnv = 0.f; meterKick = meterBass = meterDuck = 0.f; heldNote = -1;
    }
    void setParams (const Params& p)
    {
        const bool regen = p.style != pr.style || std::abs (p.density - pr.density) > 1e-4f || p.seed != pr.seed || ! havePat;
        pr = p;
        if (regen) { basePat = makePattern (p.style, p.density, p.seed); havePat = true; curBar = -1; }
    }
    const Pattern& currentPattern() const { return livePat; }
    int currentStep() const { return lastStep < 0 ? -1 : (int) (lastStep % 16); }

    // MIDI utifrån: med basgången på flyttar tangenten tonarten, annars spelar den basen. Kick-noten slår kicken.
    void midiNote (int note, float vel, bool on, int kickNote)
    {
        if (note == kickNote) { if (on) hitKick (vel); return; }
        if (pr.seqOn) { if (on) keyOverride = note % 12; return; }
        if (on) { heldNote = note; bass.noteOn ((float) note, vel, pr.bassGlide > 0.01f, 30.f, pr); }
        else if (note == heldNote) { bass.noteOff(); heldNote = -1; }
    }
    void externalKick() { hitKick (1.f); }
    // EGET LJUD: nullptr = den inbyggda synten. Ägs av den som anropar och måste leva medan det spelas.
    void setSamples (const SampleBuf* kickS, const SampleBuf* bassS) { kick.setSample (kickS); bass.setSample (bassS); }

    // NAV: BETONG berättar hur det svänger. on = false: allt som förut.
    struct NavIn { bool on = false; float swing = 0.f; uint32_t kickMask = 0; double shiftPpq = 0.0; };
    void setNav (const NavIn& n) { nav = n; if (! n.on) navStep = -1; }
    void allOff() { bass.noteOff(); heldNote = -1; }

    // n sampel; ppq/bpm från värden (playing = false: sekvenseraren tyst, MIDI spelar ändå)
    // MIDI UT: basgången (kanal 1) och kicken (kanal 2) som noter, så att GRUND kan spela andra syntar
    struct OutEv { int at; int note; int vel; bool on; int ch; };
    void setMidiOut (bool bassOut, bool kickOut, int kickNote)
    {
        if (! bassOut && bassOutNote >= 0) pushOut (0, bassOutNote, 0, false, 1), bassOutNote = -1;
        if (! kickOut && kickOutNote >= 0) pushOut (0, kickOutNote, 0, false, 2), kickOutNote = -1;
        midiBass = bassOut; midiKick = kickOut; kickNoteOut = kickNote;
    }
    int outCount() const { return outN; }
    const OutEv& outEvent (int i) const { return outEv[(size_t) i]; }
    void clearOut() { outN = 0; }

    // LÄGE: basgångens grundton viks in i ett register, så att ingen tonart hamnar för högt eller för lågt.
    //   -2: D1-C#2 (37-69 Hz)  -1: G1-F#2 (49-92 Hz)  0: D2-C#3 (73-139 Hz)  +1: G2-F#3 (98-185 Hz)
    static int bassRoot (int key, int lage)
    {
        static const int lo[4] = { 26, 31, 38, 43 };
        const int l = lo[std::clamp (lage + 2, 0, 3)];
        int r = 24 + ((key % 12) + 12) % 12;
        while (r < l) r += 12;
        while (r >= l + 12) r -= 12;
        return r;
    }

    // MULTI UT (2.2): kick, bas och rumble var för sig (före den mjuka gränsen). nullptr = används inte.
    void setMultiOut (float* k, float* b, float* r) { mK = k; mB = b; mR = r; }

    void process (float* out, int n, double ppq, double bpm, bool playing, int outBase = 0)
    {
        curBase = outBase;
        const double spb = fs * 60.0 / std::max (20.0, bpm);         // sampel per fjärdedel
        const double stepS = spb / 4.0;
        const int key = keyOverride >= 0 ? keyOverride : pr.key;
        const float outGain = std::pow (10.f, pr.outputDb / 20.f);
        for (int i = 0; i < n; ++i)
        {
            curI = i;
            if (bassOutNote >= 0 && --bassOutLeft <= 0) { pushOut (i, bassOutNote, 0, false, 1); bassOutNote = -1; }
            if (kickOutNote >= 0 && --kickOutLeft <= 0) { pushOut (i, kickOutNote, 0, false, 2); kickOutNote = -1; }
            if (playing && (pr.seqOn || nav.on))
            {
                // swing: udda sextondelar skjuts senare (med NAV: BETONGs swing och kickens släp)
                const double pos16 = (ppq - nav.shiftPpq) * 4.0 + i / stepS;
                const long st = (long) std::floor (pos16);
                const double frac = pos16 - (double) st;
                const bool odd = (st & 1) != 0;
                const double swingAt = odd ? (nav.on ? nav.swing : pr.swing) * 0.5 : 0.0;
                // NAV: basen viker undan där BETONGs kick slår, utan routing
                if (nav.on && st != navStep && frac >= swingAt)
                {
                    navStep = st;
                    if ((nav.kickMask >> (((st % 16) + 16) % 16)) & 1u) duckEnv = 1.f;
                }
                if (pr.seqOn && st != lastStep && frac >= swingAt)
                {
                    lastStep = st;
                    const long bar = st >= 0 ? st / 16 : (st - 15) / 16;
                    const int k = (int) (((st % 16) + 16) % 16);
                    if (bar != curBar) { curBar = bar; livePat = varied (basePat, pr.style, pr.variation, pr.seed, bar); }
                    if ((pr.kickOn || pr.rumbleGhost) && kickAt (pr.kickPat, k, bar)) hitKick (k == 0 ? 1.f : 0.9f);
                    if (midiKick && kickAt (pr.kickPat, k, bar))
                    {
                        if (kickOutNote >= 0) pushOut (i, kickOutNote, 0, false, 2);
                        kickOutNote = kickNoteOut; kickOutLeft = (int) (0.06f * fs);
                        pushOut (i, kickOutNote, k == 0 ? 120 : 108, true, 2);
                    }
                    const auto& s = livePat.s[(size_t) k];
                    if (s.on)
                    {
                        const auto& sc = scaleSteps (pr.scale);
                        const int deg = s.degree % (int) sc.size();
                        const int octs = s.degree / (int) sc.size();
                        const float note = (float) bassRoot (key, pr.bassOct) + 12.f * (float) (s.oct + octs) + (float) sc[(size_t) deg];
                        const float gateSec = (float) (stepS / fs) * s.len;
                        bass.noteOn (note, s.acc ? 1.f : 0.78f, s.slide && pr.style == SSyra, gateSec, pr);
                        if (midiBass)
                        {
                            const int nn = std::clamp ((int) std::lround (note), 0, 127);
                            const bool legato = s.slide && pr.style == SSyra && bassOutNote >= 0;
                            const int old = bassOutNote;
                            if (old >= 0 && ! legato) pushOut (i, old, 0, false, 1);
                            pushOut (i, nn, s.acc ? 120 : 92, true, 1);
                            if (old >= 0 && legato && old != nn) pushOut (i, old, 0, false, 1);   // överlapp = glid i syntar med legato
                            bassOutNote = nn; bassOutLeft = std::max (1, (int) (gateSec * fs));
                        }
                    }
                }
            }
            else if (! playing)
            {
                lastStep = navStep = -1;
                if (bassOutNote >= 0) { pushOut (i, bassOutNote, 0, false, 1); bassOutNote = -1; }
                if (kickOutNote >= 0) { pushOut (i, kickOutNote, 0, false, 2); kickOutNote = -1; }
            }

            const float kRaw = pr.kickOn || pr.rumbleGhost || kick.isActive() ? kick.process() : 0.f;
            const float kk = (pr.kickOn || ! pr.rumbleGhost) ? kRaw : 0.f;   // UTAN KICK: hörs inte, men matar rumblen nedan
            float bb = bass.process (pr) * pr.bassLevel;
            // SAMSPEL: basen viker undan medan kicken låter (KLISTER), mjukt tillbaka efteråt
            const float ke = kick.envNow();
            duckEnv = ke > duckEnv ? ke : duckEnv + (ke - duckEnv) * 0.0012f;
            const float dg = 1.f - pr.klister * std::min (1.f, duckEnv * 1.25f);
            bb *= dg;
            const float rr = rumble.process (kRaw, pr);
            if (mK != nullptr) mK[i] = kk * 0.5f * outGain;
            if (mB != nullptr) mB[i] = bb * 0.5f * outGain;
            if (mR != nullptr) mR[i] = rr * 0.5f * outGain;
            float y = (kk + bb + rr) * 0.5f;
            y = std::tanh (y * 1.1f) / 1.1f;                                  // mjuk gräns: låga änden slår aldrig i taket
            out[i] = y * outGain;
            meterKick = std::max (std::abs (kk), meterKick * 0.9995f);
            meterBass = std::max (std::abs (bb), meterBass * 0.9995f);
            meterDuck = 1.f - dg;
        }
    }

    float meterKick = 0, meterBass = 0, meterDuck = 0;

private:
    void pushOut (int i, int note, int vel, bool on, int ch)
    {
        if (outN < (int) outEv.size()) outEv[(size_t) outN++] = { curBase + i, note, vel, on, ch };
    }
    void hitKick (float vel)
    {
        const int key = keyOverride >= 0 ? keyOverride : pr.key;
        float hz = midiHz (24.f + (float) key + pr.kickTune);     // C1 + tonart
        while (hz > 64.f) hz *= 0.5f;
        while (hz < 40.f) hz *= 2.f;
        kick.trigger (hz, vel, pr);
        rumble.kickHit();
        duckEnv = 1.f;
    }

    float fs = 48000.f, duckEnv = 0.f;
    Params pr;
    Pattern basePat, livePat;
    bool havePat = false;
    long lastStep = -1, curBar = -1, navStep = -1;
    std::array<OutEv, 256> outEv {};
    int outN = 0, curBase = 0, curI = 0, bassOutNote = -1, bassOutLeft = 0, kickOutNote = -1, kickOutLeft = 0, kickNoteOut = 36;
    bool midiBass = false, midiKick = false;
    NavIn nav;
    int keyOverride = -1, heldNote = -1;
    Kick kick;
    Bass bass;
    Rumble rumble;
    float* mK = nullptr; float* mB = nullptr; float* mR = nullptr;
};
} // namespace grund2
