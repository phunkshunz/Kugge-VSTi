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
// MASKINHALLEN-EXTRA (allt står på "som originalet" från början):
//  - VÄXEL: rad B och C kan släppas från A och gå med eget utväxlingsförhållande och egen längd,
//    så att mönstret rör sig mot takten. LÅST = följer A exakt, som SQ-10.
//  - SLÄP: en fjärde rad, mikrotiming per steg. Steget kommer lite efter.
//  - FLER KABLAR: TRIG OUT kan också gå till STEP IN (steget hoppas över) eller START/STOP IN.
//  - KALLSTART: manualen säger att SQ-10 ska värmas i 10 minuter. Här startar den lite ostämd och hittar tonen.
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

// Kablar från TRIG OUT (utöver RESET).
enum Kabel { KIngen = 0, KStep, KStartStop };

// VÄXEL: 0 = LÅST (följer A), annars rad B/C stegar med detta förhållande per A-steg.
constexpr double kVaxel[] = { 1.0, 1.0, 3.0 / 4.0, 2.0 / 3.0, 1.0 / 2.0, 5.0 / 4.0, 4.0 / 3.0, 3.0 / 2.0, 2.0 };
constexpr const char* kVaxelNamn[] = { "LÅST", "1:1", "3:4", "2:3", "1:2", "5:4", "4:3", "3:2", "2:1" };
constexpr int kVaxelN = 9;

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

    // MASKINHALLEN-EXTRA
    std::array<float, kSteps> slap {};   // SLÄP per steg 0..1 (0 = rakt)
    bool slapPa = false;                 // SLÄP på/av (av = rakt rutnät, som originalet)
    std::array<bool, kSteps> stegPa { true, true, true, true, true, true, true, true, true, true, true, true };
                                         // steg på/av: av = ingen gate och ingen trig, spänningen stegar ändå
    std::array<int, kSteps> kabel {};    // KIngen / KStep / KStartStop per TRIG OUT
    int   vaxelB = 0, vaxelC = 0;        // index i kVaxel
    int   langdB = kSteps, langdC = kSteps;
    float kall = 0.0f;                   // KALLSTART 0..1
    std::array<float, kSteps> tid { 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f };
                                         // TID per steg 0..1: 0.5 = vanlig längd, 0 = halva, 1 = dubbla
    bool tidPa = false;                  // TID på/av (av = alla steg lika långa, som originalet)
    bool tidLas = true;                  // LÅS TAKT: varvet blir lika långt som utan TID, bara stegen inuti skevas
    float kryp = 0.0f;                   // KRYP 0..1: rattarna kryper lite för varje varv, som slitna potar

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
        posB = posC = 0; accB = accC = 0.0; emitIn = -1; tid = 0.0;
        hem();
    }

    // HEM: allt som har krupit går tillbaka till där rattarna står
    void hem() { krA.fill (0.0f); krB.fill (0.0f); krC.fill (0.0f); krT.fill (0.0f); }
    float krypA (int i) const { return krA[(size_t) (i % kSteps)]; }
    float krypB (int i) const { return krB[(size_t) (i % kSteps)]; }
    float krypC (int i) const { return krC[(size_t) (i % kSteps)]; }

    // TID: hur lång steget är jämfört med ett vanligt steg. 0..1 på ratten ger halva till dubbla längden.
    float tidFaktor (const Panel& p, int at) const
    {
        if (! p.tidPa) return 1.0f;
        auto f = [&] (int i) { return std::exp2 ((std::clamp (p.tid[(size_t) i] + krT[(size_t) i], 0.0f, 1.0f) - 0.5f) * 2.0f); };
        float v = f (at % kSteps);
        if (p.tidLas)
        {
            float sum = 0.0f;
            for (int i = 0; i < kSteps; ++i) sum += f (i);
            v *= (float) kSteps / std::max (0.001f, sum);   // medel = 1: varvet håller takten
        }
        return v;
    }
    // Det här stegets fart (steg per sekund) med TID
    double stegHz (const Panel& p, int at) const { return stepHz (p) / std::max (0.05f, tidFaktor (p, at)); }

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
    static bool pa (const Panel& p, int at) { return p.stegPa[(size_t) (at % kSteps)]; }
    // FÖLJ DAW: var i steget DAW:en står när den startar (0..1), så att stegen hamnar på rutnätet
    void setPhase (double f) { phase = std::clamp (f, 0.0, 0.999999); }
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
        if (serie (p.mode)) return at < kSteps ? volt (p.a[(size_t) at] + krA[(size_t) at], true, p.range5) : volt (p.b[(size_t) (at - kSteps)] + krB[(size_t) (at - kSteps)], true, p.range5);
        return volt (p.a[(size_t) (at % kSteps)] + krA[(size_t) (at % kSteps)], true, p.range5);
    }
    float stegB (const Panel& p, int at) const
    {
        if (serie (p.mode)) return stegA (p, at);
        const int r = radB (p, at) % kSteps;
        return volt (p.b[(size_t) r] + krB[(size_t) r], true, p.range5);
    }
    float stegC (const Panel& p, int at) const { const int r = radC (p, at) % kSteps; return volt (p.c[(size_t) r] + krC[(size_t) r], false, p.range5); }

    // Vilket steg rad B och C står på. LÅST = samma som A.
    int radB (const Panel& p, int at) const { return (p.vaxelB == 0 || serie (p.mode)) ? at % kSteps : posB; }
    int radC (const Panel& p, int at) const { return p.vaxelC == 0 ? at % kSteps : posC; }
    int posRadB (const Panel& p) const { return radB (p, pos); }
    int posRadC (const Panel& p) const { return radC (p, pos); }

    float voltA() const { return outA; }
    float voltB() const { return outB; }
    float voltC() const { return outC; }
    bool  gate() const  { return gateLeft > 0; }

    // ---------------------------------------------------------------- ett sampel
    // Returnerar true när ett nytt steg nåddes (TRIG OUT för steget = (pos % 12) + 1).
    bool tick (const Panel& p)
    {
        bool nytt = false;   // ett nytt steg nåddes (logiskt)
        tid += 1.0 / sr;

        if (running && bas (p.mode) != 0)
        {
            if (! started)
            {
                // första steget spelas direkt när man trycker START
                started = true; pos = 0; posB = posC = 0; accB = accC = 0.0; nytt = true;
            }
            else
            {
                phase += stegHz (p, pos) / sr;
                if (phase >= 1.0)
                {
                    phase -= std::floor (phase);
                    nytt = framat (p);
                }
            }
        }

        if (pendingStep)
        {
            pendingStep = false;
            if (! started && ! running) { started = true; pos = 0; posB = posC = 0; accB = accC = 0.0; nytt = true; }
            else nytt = framat (p) || nytt;
        }

        // SLÄP: steget kommer lite efter (högst 45 % av steget, så det aldrig krockar med nästa)
        bool advanced = false;
        if (nytt)
        {
            if (emitIn >= 0) advanced = true;   // ett släpat steg som inte hunnit komma: släpp det nu
            const double stepSamples = sr / std::max (0.01, stegHz (p, pos));
            const float sl = p.slapPa ? std::clamp (p.slap[(size_t) (pos % kSteps)], 0.0f, 1.0f) : 0.0f;
            const int64_t d = (int64_t) (sl * 0.45 * stepSamples);
            if (d > 0) emitIn = d; else { emitIn = -1; advanced = true; }
        }
        else if (emitIn > 0 && --emitIn == 0) { emitIn = -1; advanced = true; }

        if (advanced)
        {
            targetA = stegA (p, pos); targetB = stegB (p, pos); outC = stegC (p, pos);
            // MULTIPLE TRIG OUT: pulsen är DUTY av steglängden. Längst åt höger bryts den ändå vid varje steg.
            const double stepSec = 1.0 / std::max (0.01, stegHz (p, pos));
            const double d = 0.03 + 0.93 * (double) std::clamp (p.duty, 0.0f, 1.0f);
            gateLen = std::max<int64_t> (1, (int64_t) (d * stepSec * sr));
            gateLeft = p.stegPa[(size_t) (pos % kSteps)] ? gateLen : 0;   // avstängt steg: ingen gate
        }
        else if (gateLeft > 0) --gateLeft;

        // PORTAMENTO: en enkel RC-glidning mot stegets spänning (0 = rakt hopp)
        outA = glid (outA, targetA, p.portA);
        outB = glid (outB, targetB, p.portB);
        return advanced;
    }

    // Spänningen ut med KALLSTART: ostämd när den är kall, hittar tonen efter en halv minut. Lite glapp blir kvar.
    float utA (const Panel& p) const { return outA + drift (p, 0); }
    float utB (const Panel& p) const { return outB + drift (p, 1); }

    float drift (const Panel& p, int k) const
    {
        if (p.kall <= 0.0f) return 0.0f;
        const double t = tid, o = k * 1.37;
        const double n1 = 0.6 * std::sin (0.23 * t + o) + 0.4 * std::sin (0.071 * t + 2.0 * o + 1.0);
        const double n2 = 0.5 * std::sin (1.9 * t + o) + 0.5 * std::sin (0.61 * t + 3.1 * o);
        const double varm = std::exp (-t / 30.0);
        return (float) (p.kall * (0.25 * varm * (1.0 + n1) + 0.015 * n2));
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
        int next = pos;

        // Ett varv runt: STEP IN-kablar kan hoppa över steg, men aldrig alla (då står den still)
        for (int guard = 0; guard < 2 * kSteps + 1; ++guard)
        {
            next = next + 1;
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

            const int kab = p.kabel[(size_t) (next % kSteps)];
            if (kab == KStartStop)
            {
                // TRIG OUT till START/STOP IN: som att trycka på knappen när steget nås
                if (running) { running = false; nollstall(); return false; }
                if (bas (p.mode) != 0) { running = true; phase = 0.0; started = true; }
            }
            if (kab == KStep && next != 0) continue;   // TRIG OUT till STEP IN: steget hoppas över direkt
            break;
        }

        const int prev = pos;
        pos = next;
        if (next <= prev) krypa (p);   // ett varv har gått: rattarna kryper lite

        // VÄXEL: rad B och C stegar med eget förhållande och egen längd (LÅST = följer A)
        auto vaxla = [&] (int vaxel, int langd, int& rp, double& acc) {
            if (vaxel <= 0) return;
            acc += kVaxel[std::clamp (vaxel, 0, kVaxelN - 1)];
            const int L = std::clamp (langd, 1, kSteps);
            while (acc >= 1.0) { acc -= 1.0; rp = (rp + 1) % L; }
        };
        (void) prev;
        vaxla (p.vaxelB, p.langdB, posB, accB);
        vaxla (p.vaxelC, p.langdC, posC, accC);
        return true;
    }

    // KRYP: en slumpvandring per ratt som dras tillbaka mot hem, så den aldrig kryper iväg helt.
    // Fullt KRYP: A under en kvarts halvton (tonerna stannar i skalan), B ±0,045 av ratten, mer på C och TID.
    void krypa (const Panel& p)
    {
        if (p.kryp <= 0.0f) return;
        const float k = p.kryp;
        auto vandra = [&] (std::array<float, kSteps>& a, float steg, float tak) {
            for (auto& x : a) x = std::clamp (x * 0.93f + steg * k * brus(), -tak * k, tak * k);
        };
        // A (tonhöjd) kryper bara under en kvarts halvton, så att MIDI-tonerna aldrig hamnar fel i skalan.
        // B (oftast filter), C och TID får krypa mer.
        const float tonTak = p.range5 ? 0.002f : 0.01f;
        vandra (krA, tonTak * 0.3f, tonTak); vandra (krB, 0.014f, 0.045f); vandra (krC, 0.025f, 0.08f); vandra (krT, 0.04f, 0.15f);
    }
    float brus()   // -1..1, xorshift
    {
        rng ^= rng << 13; rng ^= rng >> 7; rng ^= rng << 17;
        return (float) ((double) (rng >> 11) / 4503599627370496.0) - 1.0f;
    }

    void nollstall() { pos = 0; phase = 0.0; started = false; gateLeft = 0; posB = posC = 0; accB = accC = 0.0; emitIn = -1; }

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
    int64_t gateLeft = 0, gateLen = 0, emitIn = -1;
    int posB = 0, posC = 0;
    double accB = 0.0, accC = 0.0, tid = 0.0;
    float outA = 0.0f, outB = 0.0f, outC = 0.0f, targetA = 0.0f, targetB = 0.0f;
    std::array<float, kSteps> krA {}, krB {}, krC {}, krT {};
    uint64_t rng = 0x9E3779B97F4A7C15ull;
};
} // namespace kugge
