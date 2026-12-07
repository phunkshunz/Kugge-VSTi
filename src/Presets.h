#pragma once

// KUGGE · presets och SLUMP
//
// Presets skrivs som toner (halvtoner från grundtonen) i stället för rattvärden, så att de
// låter rätt med RANGE ±1 V (1 V = 12 halvtoner). Ingen JUCE här.

#include <array>
#include <cstdint>
#include <cmath>
#include <algorithm>
#include "Motor.h"

namespace kugge
{
struct Preset
{
    const char* grupp;
    const char* namn;
    int mode;                          // 0..5 (a..f)
    int reset;                         // 0 = ingen kabel, annars TRIG OUT-steget
    int speedIdx;                      // index i kSynkSlag (5 = 1/16)
    float duty, portA, portB;
    int vaxelB, langdB, vaxelC, langdC;
    std::array<int, kSteps> ton;       // A: halvtoner, -12..+12
    std::array<float, kSteps> b;       // B: 0..1 (filter / CC)
    std::array<float, kSteps> c;       // C: 0..1 (velocity / betoning)
    std::array<float, kSteps> slap;    // SLÄP: 0..1
    int stepKabel;                     // 0 = ingen, annars ett steg som går till STEP IN (hoppas över)
};

// Halvton till A-rattens läge vid RANGE ±1 V
inline float tonTillRatt (int semi) { return std::clamp (0.5f + (float) semi / 24.0f, 0.0f, 1.0f); }

inline const std::array<Preset, 32>& presets()
{
    using A = std::array<int, kSteps>;
    using F = std::array<float, kSteps>;
    const F flat { 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f };
    const F noll {};
    const F acc4 { 1, .45f, .6f, .45f, 1, .45f, .6f, .45f, 1, .45f, .6f, .45f };
    const F acc3 { 1, .4f, .55f, 1, .4f, .55f, 1, .4f, .55f, 1, .4f, .55f };
    const F rise { .15f, .22f, .29f, .36f, .43f, .5f, .57f, .64f, .71f, .78f, .85f, .92f };
    const F wave { .3f, .45f, .62f, .75f, .62f, .45f, .3f, .22f, .35f, .55f, .7f, .5f };
    const F drag1 { 0, .25f, 0, .45f, 0, .2f, 0, .55f, 0, .25f, 0, .4f };
    const F drag2 { 0, 0, .6f, 0, 0, .3f, 0, 0, .7f, 0, .2f, 0 };
    const F drag3 { 0, .15f, .1f, .3f, 0, .15f, .1f, .35f, 0, .2f, .1f, .3f };

    static const std::array<Preset, 32> p {{
        // ---------------------------------------------------------------- MINIMAL
        { "MINIMAL", "Fuktig betong",      1, 9,  5, .35f, 0,    .2f, 2, 5, 0, 12, A { 0, 0, 7, 0, 0, 3, 0, 10, 0, 0, 5, 0 }, wave, acc4, drag1, 0 },
        { "MINIMAL", "Perlon-häng",        1, 8,  5, .25f, 0,    .3f, 3, 7, 0, 12, A { 0, 12, 0, 0, 7, 0, 0, 0, 3, 0, 0, 0 }, rise, acc3, drag2, 0 },
        { "MINIMAL", "Glapp i kuggen",     1, 0,  5, .3f,  .1f,  0,   2, 9, 2, 5,  A { 0, 0, 0, 3, 0, 0, 5, 0, 0, 0, 3, 7 }, wave, acc4, drag3, 4 },
        { "MINIMAL", "Klick och tystnad",  1, 6,  6, .15f, 0,    0,   0, 12, 0, 12, A { 0, 0, 12, 0, 0, 0, 0, 0, 0, 0, 0, 0 }, flat, F { 1, .2f, .7f, .2f, .5f, .2f, .2f, .2f, .2f, .2f, .2f, .2f }, drag2, 0 },
        { "MINIMAL", "Källarvalv",         1, 11, 5, .45f, .2f,  .4f, 6, 4, 0, 12, A { 0, -5, 0, -2, 0, -5, 0, 0, -7, 0, -2, 0 }, rise, acc4, drag1, 0 },
        { "MINIMAL", "Mikroskiften",       1, 0,  5, .3f,  0,    .1f, 5, 11, 4, 7, A { 0, 3, 0, 0, 3, 0, 0, 3, 0, 0, 5, 0 }, wave, acc3, drag3, 0 },
        { "MINIMAL", "Båtvarvet 4:00",     1, 10, 5, .4f,  .15f, .3f, 2, 6, 3, 8,  A { 0, 0, 7, 0, 10, 0, 0, 7, 0, 12, 0, 0 }, wave, acc4, drag1, 0 },
        { "MINIMAL", "Ett snäpp i taget",  0, 0,  5, .5f,  0,    0,   0, 12, 0, 12, A { 0, 2, 3, 5, 7, 8, 10, 12, 10, 8, 7, 5 }, rise, flat, noll, 0 },

        // ---------------------------------------------------------------- TECHNO
        { "TECHNO", "Rullande bas",        1, 9,  5, .55f, 0,    .25f, 2, 5, 0, 12, A { 0, 0, 12, 0, 0, 0, 10, 0, 0, 12, 0, 7 }, wave, acc4, noll, 0 },
        { "TECHNO", "Drumcode 1997",       1, 0,  5, .5f,  0,    .2f,  0, 12, 0, 12, A { 0, 0, 0, 0, 3, 0, 0, 0, 5, 0, 3, 0 }, rise, acc4, noll, 0 },
        { "TECHNO", "Hypnos 3:4",          1, 0,  5, .45f, .1f,  .3f,  2, 12, 0, 12, A { 0, 7, 0, 3, 0, 7, 0, 10, 0, 7, 0, 3 }, wave, acc3, noll, 0 },
        { "TECHNO", "Filtret som vandrar", 1, 7,  5, .5f,  0,    .5f,  5, 9, 0, 12, A { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 }, rise, acc4, noll, 0 },
        { "TECHNO", "Stålpressen",         1, 0,  5, .7f,  0,    0,    0, 12, 3, 9,  A { 0, -12, 0, 0, -12, 0, 0, 0, -12, 0, 0, 0 }, wave, acc4, noll, 0 },
        { "TECHNO", "Sodium",              1, 11, 5, .4f,  .25f, .3f,  3, 7, 0, 12, A { 0, 3, 7, 10, 7, 3, 0, 3, 7, 10, 12, 10 }, wave, acc3, noll, 0 },
        { "TECHNO", "Tunnelbana",          4, 0,  5, .5f,  0,    .2f,  0, 12, 2, 10, A { 0, 0, 5, 0, 0, 7, 0, 0, 5, 0, 3, 0 }, rise, acc4, drag3, 0 },
        { "TECHNO", "Peak 05:30",          1, 0,  7, .5f,  0,    .3f,  5, 12, 0, 12, A { 0, 0, 12, 0, 0, 12, 0, 0, 12, 0, 10, 12 }, rise, acc4, noll, 0 },

        // ---------------------------------------------------------------- ELECTRO
        { "ELECTRO", "Miami 808",          1, 0,  5, .6f,  0,    .2f,  0, 12, 0, 12, A { 0, 0, -5, 0, 0, 0, 3, 0, -5, 0, 0, 0 }, wave, F { 1, .2f, .2f, .2f, .2f, .2f, 1, .2f, .2f, .2f, .5f, .2f }, noll, 0 },
        { "ELECTRO", "E Reddi Rolling",    1, 9,  5, .55f, .2f,  .25f, 2, 5, 0, 12, A { 0, 0, 12, 0, 10, 0, 7, 0, 0, 3, 0, 5 }, wave, acc4, noll, 0 },
        { "ELECTRO", "Robotlinje",         4, 0,  5, .7f,  .3f,  .2f,  0, 12, 0, 12, A { 0, 3, 7, 10, 12, 10, 7, 3, 0, -2, 0, 3 }, rise, acc4, noll, 0 },
        { "ELECTRO", "Breakdance",         1, 0,  5, .45f, 0,    .3f,  0, 12, 0, 12, A { 0, 0, 0, 7, 0, 0, 5, 0, 0, 3, 0, 0 }, wave, F { 1, .3f, .3f, .9f, .3f, .3f, .9f, .3f, .3f, .9f, .3f, .3f }, noll, 0 },
        { "ELECTRO", "Kraftverk",          1, 0,  5, .5f,  0,    0,    0, 12, 0, 12, A { 0, 12, 7, 12, 0, 12, 7, 12, 3, 15, 10, 15 }, flat, acc4, noll, 0 },
        { "ELECTRO", "Snubblande klocka",  1, 0,  5, .5f,  0,    .2f,  0, 12, 0, 12, A { 0, 0, 7, 0, 3, 0, 0, 5, 0, 7, 0, 3 }, wave, F { 1, .1f, .6f, .1f, 1, .1f, .1f, .6f, .1f, 1, .1f, .1f }, noll, 0 },
        { "ELECTRO", "Detroit 4 AM",       1, 8,  5, .45f, .15f, .35f, 3, 7, 0, 12, A { 0, 3, 0, 7, 0, 10, 0, 7, 0, 0, 0, 0 }, rise, acc3, drag3, 0 },
        { "ELECTRO", "Cyberbas",           1, 0,  6, .6f,  .1f,  .2f,  2, 12, 0, 12, A { 0, 0, 12, 0, 0, 10, 0, 0, 7, 0, 5, 0 }, wave, acc3, noll, 0 },

        // ---------------------------------------------------------------- SQ-10 (rena, utan extra)
        { "SQ-10", "12 steg rakt",         1, 0,  5, .5f,  0,    0,    0, 12, 0, 12, A { 0, 3, 5, 7, 10, 12, 10, 7, 5, 3, 0, -2 }, flat, flat, noll, 0 },
        { "SQ-10", "8 steg (kabel 9)",     1, 9,  5, .5f,  0,    0,    0, 12, 0, 12, A { 0, 0, 7, 0, 3, 0, 10, 0, 0, 0, 0, 0 }, wave, acc4, noll, 0 },
        { "SQ-10", "7 mot 4/4",            1, 8,  5, .5f,  0,    0,    0, 12, 0, 12, A { 0, 5, 0, 7, 0, 3, 10, 0, 0, 0, 0, 0 }, wave, flat, noll, 0 },
        { "SQ-10", "24 steg i serie",      4, 0,  5, .5f,  .15f, .15f, 0, 12, 0, 12, A { 0, 2, 3, 5, 7, 8, 10, 12, 10, 8, 7, 5 }, flat, acc4, noll, 0 },
        { "SQ-10", "En gång",              2, 0,  4, .6f,  .2f,  0,    0, 12, 0, 12, A { 12, 10, 7, 5, 3, 0, -2, -5, -7, -9, -10, -12 }, rise, flat, noll, 0 },
        { "SQ-10", "Portamento-glid",      1, 0,  4, .9f,  .5f,  .3f,  0, 12, 0, 12, A { 0, 12, 0, 7, 0, 10, 0, 3, 0, 12, 0, 5 }, wave, flat, noll, 0 },
        { "SQ-10", "Manualens exempel",    1, 0,  4, .5f,  0,    0,    0, 12, 0, 12, A { 0, 2, 4, 5, 7, 9, 11, 12, 11, 9, 7, 5 }, rise, flat, noll, 0 },
        { "SQ-10", "Stegat för hand",      0, 0,  5, .5f,  0,    0,    0, 12, 0, 12, A { 0, 3, 7, 12, 7, 3, 0, 3, 7, 12, 15, 12 }, flat, flat, noll, 0 },
    }};
    return p;
}

// ---------------------------------------------------------------- SLUMP
// Enkel slumpgenerator (xorshift) så att motorn klarar sig utan JUCE.
struct Slump
{
    uint32_t s = 0x9e3779b9u;
    void seed (uint32_t v) { s = v ? v : 0x9e3779b9u; }
    uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    float f() { return (float) (next() & 0xffffff) / (float) 0x1000000; }
    int i (int n) { return (int) (next() % (uint32_t) std::max (1, n)); }
};

// Toner i moll-pentatonisk och frygisk: låter techno direkt
inline int slumpTon (Slump& r)
{
    static const int skala[] = { -12, -5, -2, 0, 0, 0, 3, 5, 7, 7, 10, 12, 15 };
    return skala[r.i ((int) (sizeof (skala) / sizeof (int)))];
}
} // namespace kugge
