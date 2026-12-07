#pragma once

// KUGGE · motorn
//
// En kopia av Korg SQ-10 (1978), byggd efter originalmanualen, inte efter känsla.
// Ingen JUCE här, så motorn kan testas och renderas offline.
//
// Det som finns på originalet (manualens nummer inom parentes):
//  - 3 kanaler (A, B, C) × 12 steg, en ratt per steg och kanal (18).
//  - Lägesväljare med 6 lägen (9):
//      a STEGAT        3×12, ett steg per tryck på STEP eller extern trigger
//      b KONTINUERLIGT 3×12, START/STOP kör runt i klockans takt, nytt tryck stoppar och nollställer
//      c EN GÅNG       3×12, kör ett varv, stannar och nollställer vid sista steget
//      d, e, f         samma som a, b, c men A och B i serie: A1–12 sedan B1–12, max 24 steg. C har kvar 12.
//  - Spänningsstyrd klocka (1): SPEED-ratt, LINEAR IN (2), ×2-VOLT (3) och ÷2-VOLT (4).
//    Kanal C kan kopplas till klockan och styra avståndet mellan stegen.
//  - TRIG OUT per steg (14). En kabel från ett stegs TRIG OUT till RESET IN (15) gör slingan kortare:
//    när sekvensen når det steget börjar den om på steg 1.
//  - MULTIPLE TRIG OUT (13) med DUTY (11): en puls per steg, DUTY sätter bredden.
//  - PORTAMENTO A och B (10): mjukar upp spänningsändringen mellan stegen.
//  - RANGE ±1 V / ±5 V för A och B (16). C går 0 till +5 V.
//  - Analog mixer (19): IN 1 + IN 2 = OUT, här som A + B.
//
// Spänning: A och B är -1..+1 V eller -5..+5 V, C är 0..+5 V. 1 V per oktav när en kanal styr tonhöjd.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace kugge
{
constexpr int kSteps = 12;

enum Mode { Stegat = 0, Kontinuerligt, EnGang, SerieStegat, SerieKontinuerligt, SerieEnGang };

inline bool serie (int mode) { return mode >= SerieStegat; }
inline int  bas (int mode) { return mode % 3; }   // 0 stegat, 1 kontinuerligt, 2 en gång

// Vart kanal C (eller inget) är kopplad på klockan.
enum CTill { CIngen = 0, CLinear, CGanger2, CDelat2 };

struct Panel
{
    std::array<float, kSteps> a {}, b {}, c {};   // rattarna 0..1 (A och B: 0.5 = 0 V)
    int   mode = Kontinuerligt;
    int   resetStep = 0;          // 0 = ingen kabel, 1..12 = TRIG OUT från det steget till RESET IN
    float speed = 0.5f;           // SPEED-ratten 0..1
    float linIn = 0.0f;           // LINEAR IN, 0..5 V
    float x2In = 0.0f;            // ×2-VOLT, 0..5 V
    float d2In = 0.0f;            // ÷2-VOLT, 0..5 V
    int   cTill = CIngen;         // kabel från C OUT till en klockingång
    float duty = 0.5f;            // DUTY 0..1
    float portA = 0.0f, portB = 0.0f;
    bool  range5 = true;          // RANGE: true = ±5 V, false = ±1 V

    // Klockan i en DAW: synkad mot värdens tempo. SPEED väljer då steglängd i stället för Hz.
    bool  synk = true;
    double bpm = 120.0;
};

// Klockans grundfart i Hz från SPEED-ratten (fri klocka). Ungefär 0,25 till 30 steg i sekunden, exponentiellt.
inline double friHz (float speed) { return 0.25 * std::pow (120.0, (double) std::clamp (speed, 0.0f, 1.0f)); }

// Synkad klocka: SPEED väljer steglängd, från 1 takt till 1/32.
constexpr double kSynkSlag[] = { 4.0, 2.0, 1.0, 0.5, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125 };
constexpr const char* kSynkNamn[] = { "1/1", "1/2", "1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32" };
constexpr int kSynkN = 8;
inline int synkIndex (float speed) { return std::clamp ((int) std::floor (speed * kSynkN), 0, kSynkN - 1); }

struct Steg
{
    int  pos = 0;          // 0..11 (3×12) eller 0..23 (serie)
    bool trig = false;     // nytt steg nåddes detta sampel
};

class Motor
{
public:
    void prepare (double sampleRate) { sr = sampleRate; reset(); }

    void reset()
    {
        pos = 0; phase = 0.0; running = false; gateLeft = 0; gateLen = 0;
        outA = targetA = 0.0f; outB = targetB = 0.0f; started = false;
    }

    // ---------------------------------------------------------------- kontroller (manualens 5, 6, 7, 8)
    void startStop (const Panel& p)
    {
        if (bas (p.mode) == 0) return;                     // stegat läge: START/STOP gör inget
        if (running) { running = false; nollstall(); }     // "Depressing START/STOP again will halt the sequencer and reset"
        else { running = true; phase = 0.0; started = false; }
    }

    void start (const Panel& p) { if (! running) startStop (p); }
    void stop  (const Panel& p) { if (running) startStop (p); }

    // STEP-knappen eller extern trigger: ett steg framåt. Fungerar i alla lägen, som på originalet.
    void step (const Panel& p) { pendingStep = true; (void) p; }

    bool isRunning() const { return running; }
    int  position() const { return pos; }
    int  length (const Panel& p) const { return serie (p.mode) ? 2 * kSteps : kSteps; }

    // ---------------------------------------------------------------- spänningar
    // Rattvärde till volt. A och B bipolära, C 0..5 V.
    static float volt (float knob, bool bipolar, bool range5)
    {
        if (! bipolar) return std::clamp (knob, 0.0f, 1.0f) * 5.0f;
        const float v = (std::clamp (knob, 0.0f, 1.0f) * 2.0f - 1.0f);
        return v * (range5 ? 5.0f : 1.0f);
    }

    // Spänningen för steg pos på kanal A/B/C (före portamento).
    // Serie: A-utgången (och B) spelar A1–12 och sedan B1–12. C går alltid sina 12.
    float stegA (const Panel& p, int at) const
    {
        if (serie (p.mode)) return at < kSteps ? volt (p.a[(size_t) at], true, p.range5) : volt (p.b[(size_t) (at - kSteps)], true, p.range5);
        return volt (p.a[(size_t) (at % kSteps)], true, p.range5);
    }
    float stegB (const Panel& p, int at) const
    {
        if (serie (p.mode)) return stegA (p, at);
        return volt (p.b[(size_t) (at % kSteps)], true, p.range5);
    }
    float stegC (const Panel& p, int at) const { return volt (p.c[(size_t) (at % kSteps)], false, p.range5); }

    float voltA() const { return outA; }
    float voltB() const { return outB; }
    float voltC() const { return outC; }
    bool  gate() const  { return gateLeft > 0; }

    // ---------------------------------------------------------------- ett sampel
    // Returnerar true när ett nytt steg nåddes (TRIG OUT för steget = (pos % 12) + 1).
    bool tick (const Panel& p)
    {
        bool advanced = false;

        if (running && bas (p.mode) != 0)
        {
            if (! started)
            {
                // första steget spelas direkt när man trycker START
                started = true; pos = 0; advanced = true;
            }
            else
            {
                phase += stepHz (p) / sr;
                if (phase >= 1.0)
                {
                    phase -= std::floor (phase);
                    advanced = framat (p);
                }
            }
        }

        if (pendingStep)
        {
            pendingStep = false;
            if (! started && ! running) { started = true; pos = 0; advanced = true; }
            else advanced = framat (p) || advanced;
        }

        if (advanced)
        {
            targetA = stegA (p, pos); targetB = stegB (p, pos); outC = stegC (p, pos);
            // MULTIPLE TRIG OUT: pulsen är DUTY av steglängden. Längst åt höger bryts den ändå vid varje steg.
            const double stepSec = 1.0 / std::max (0.01, stepHz (p));
            const double d = 0.03 + 0.93 * (double) std::clamp (p.duty, 0.0f, 1.0f);
            gateLen = std::max<int64_t> (1, (int64_t) (d * stepSec * sr));
            gateLeft = gateLen;
        }
        else if (gateLeft > 0) --gateLeft;

        // PORTAMENTO: en enkel RC-glidning mot stegets spänning (0 = rakt hopp)
        outA = glid (outA, targetA, p.portA);
        outB = glid (outB, targetB, p.portB);
        return advanced;
    }

    // Klockans fart i steg per sekund, med klockingångarna och ev. kanal C.
    double stepHz (const Panel& p) const
    {
        double hz = p.synk ? (p.bpm / 60.0) / kSynkSlag[synkIndex (p.speed)] : friHz (p.speed);
        float lin = p.linIn, x2 = p.x2In, d2 = p.d2In;
        if (p.cTill == CLinear)  lin += outC;
        if (p.cTill == CGanger2) x2 += outC;
        if (p.cTill == CDelat2)  d2 += outC;
        hz *= 1.0 + (double) std::clamp (lin, 0.0f, 10.0f) / 5.0;          // LINEAR IN: 5 V = dubbla farten
        hz *= std::pow (2.0, (double) std::clamp (x2, 0.0f, 10.0f));       // ×2-VOLT: dubbelt per volt
        hz /= std::pow (2.0, (double) std::clamp (d2, 0.0f, 10.0f));       // ÷2-VOLT: hälften per volt
        return std::clamp (hz, 0.01, 2000.0);
    }

private:
    // Ett steg framåt. Hanterar RESET-kabeln, sista steget och EN GÅNG.
    bool framat (const Panel& p)
    {
        const int len = length (p);
        int next = pos + 1;

        if (next >= len)
        {
            if (bas (p.mode) == 2 && running) { running = false; nollstall(); return false; }   // EN GÅNG: stannar och nollställer
            next = 0;
        }

        // RESET-kabeln: TRIG OUT från steg N till RESET IN. När steget nås hoppar sekvensen till steg 1 direkt,
        // så steg N hörs aldrig. Kabel från steg 9 ger alltså en slinga på 8 steg.
        if (p.resetStep > 0 && (next % kSteps) == p.resetStep - 1)
        {
            if (bas (p.mode) == 2 && running && next != 0) { running = false; nollstall(); return false; }
            next = 0;
        }

        pos = next;
        return true;
    }

    void nollstall() { pos = 0; phase = 0.0; started = false; gateLeft = 0; }

    float glid (float y, float target, float port) const
    {
        if (port <= 0.001f) return target;
        const double tau = 0.002 + 1.5 * std::pow ((double) port, 2.0);   // upp till 1,5 s
        const double k = 1.0 - std::exp (-1.0 / (tau * sr));
        return y + (float) k * (target - y);
    }

    double sr = 48000.0, phase = 0.0;
    int pos = 0;
    bool running = false, started = false, pendingStep = false;
    int64_t gateLeft = 0, gateLen = 0;
    float outA = 0.0f, outB = 0.0f, outC = 0.0f, targetA = 0.0f, targetB = 0.0f;
};
} // namespace kugge
