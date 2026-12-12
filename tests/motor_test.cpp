// KUGGE: testar att motorn beter sig som SQ-10-manualen säger.
// g++ -O2 -std=c++17 -Isrc tests/motor_test.cpp -o motor_test && ./motor_test
#include "Motor.h"
#include <cstdio>
#include <vector>

using namespace kugge;
static int fel = 0;
#define KOLLA(c, msg) do { if (! (c)) { std::printf ("FEL: %s\n", msg); ++fel; } else std::printf ("ok: %s\n", msg); } while (0)

// Kör motorn i n sampel och samlar stegen som nåddes.
static std::vector<int> kor (Motor& m, const Panel& p, long n, double sr = 48000.0)
{
    std::vector<int> s;
    for (long i = 0; i < n; ++i) if (m.tick (p)) s.push_back (m.position());
    (void) sr;
    return s;
}

int main()
{
    const double sr = 48000.0;
    Panel p;
    p.synk = true; p.bpm = 120.0; p.speed = 0.7f;   // index 5 = 1/16 -> 8 steg i sekunden
    for (int i = 0; i < kSteps; ++i) { p.a[(size_t) i] = 0.5f + 0.01f * i; p.b[(size_t) i] = 0.2f; p.c[(size_t) i] = i / 11.0f; }

    // b KONTINUERLIGT: 12 steg och sedan steg 1 igen
    {
        Motor m; m.prepare (sr); p.mode = Kontinuerligt;
        m.startStop (p);
        auto s = kor (m, p, (long) (sr * 2.0));   // 2 s = 16 steg
        KOLLA (s.size() == 16, "kontinuerligt: 16 steg på 2 s vid 1/16 och 120 BPM");
        KOLLA (s.size() >= 14 && s[0] == 0 && s[11] == 11 && s[12] == 0, "kontinuerligt: 1..12 och sedan 1 igen");
        m.startStop (p);
        KOLLA (! m.isRunning() && m.position() == 0, "START/STOP igen stoppar och nollställer");
    }

    // RESET-kabel från steg 9: slingan blir 8 steg
    {
        Motor m; m.prepare (sr); p.mode = Kontinuerligt; p.resetStep = 9;
        m.startStop (p);
        auto s = kor (m, p, (long) (sr * 2.0));
        bool ok = s.size() == 16;
        for (size_t i = 0; i < s.size(); ++i) if (s[i] != (int) (i % 8)) ok = false;
        KOLLA (ok, "kabel från TRIG OUT 9 till RESET IN: slingan är steg 1..8");
        p.resetStep = 0;
    }

    // c EN GÅNG: ett varv, sedan stannar den och nollställs
    {
        Motor m; m.prepare (sr); p.mode = EnGang;
        m.startStop (p);
        auto s = kor (m, p, (long) (sr * 3.0));
        KOLLA (s.size() == 12, "en gång: exakt 12 steg");
        KOLLA (! m.isRunning() && m.position() == 0, "en gång: stannar och nollställer vid sista steget");
    }

    // a STEGAT: klockan gör inget, bara STEP flyttar
    {
        Motor m; m.prepare (sr); p.mode = Stegat;
        m.startStop (p);
        auto s = kor (m, p, (long) sr);
        KOLLA (s.empty(), "stegat: START/STOP och klockan flyttar inget");
        int n = 0;
        for (int k = 0; k < 14; ++k) { m.step (p); n += (int) kor (m, p, 10).size(); }
        KOLLA (n == 14 && m.position() == 1, "stegat: 14 tryck på STEP = 14 steg, runt till steg 2");
    }

    // e SERIE KONTINUERLIGT: 24 steg, A1–12 sedan B1–12, C har kvar 12
    {
        Motor m; m.prepare (sr); p.mode = SerieKontinuerligt;
        m.startStop (p);
        std::vector<float> va, vc;
        for (long i = 0; i < (long) (sr * 3.5); ++i) if (m.tick (p)) { va.push_back (m.stegA (p, m.position())); vc.push_back (m.voltC()); }
        KOLLA (va.size() >= 25, "serie: minst 25 steg på 3,5 s");
        const float a1 = Motor::volt (p.a[0], true, true), b1 = Motor::volt (p.b[0], true, true);
        KOLLA (std::fabs (va[0] - a1) < 1e-4f && std::fabs (va[12] - b1) < 1e-4f && std::fabs (va[24] - a1) < 1e-4f, "serie: A1..A12, B1..B12, sedan A1");
        KOLLA (std::fabs (vc[12] - vc[0]) < 1e-4f, "serie: C går sina 12 steg");
    }

    // ÷2-VOLT: 1 V halverar farten
    {
        Panel q = p; q.mode = Kontinuerligt; q.d2In = 1.0f;
        Motor m; m.prepare (sr); m.startStop (q);
        auto s = kor (m, q, (long) (sr * 2.0));
        KOLLA (s.size() == 8, "÷2-VOLT 1 V: halva farten (8 steg på 2 s)");
        q.d2In = 0.0f; q.x2In = 1.0f;
        Motor m2; m2.prepare (sr); m2.startStop (q);
        KOLLA (kor (m2, q, (long) (sr * 2.0)).size() == 32, "×2-VOLT 1 V: dubbla farten (32 steg på 2 s)");
    }

    // RANGE och spänningar
    {
        KOLLA (std::fabs (Motor::volt (1.0f, true, true) - 5.0f) < 1e-5f && std::fabs (Motor::volt (0.0f, true, false) + 1.0f) < 1e-5f, "RANGE: ±5 V och ±1 V");
        KOLLA (std::fabs (Motor::volt (1.0f, false, true) - 5.0f) < 1e-5f && Motor::volt (0.0f, false, true) == 0.0f, "C: 0 till +5 V");
    }

    // DUTY: pulsens längd följer ratten
    {
        Panel q = p; q.mode = Kontinuerligt; q.duty = 0.0f;
        Motor m; m.prepare (sr); m.startStop (q);
        long on = 0; for (long i = 0; i < (long) sr; ++i) { m.tick (q); if (m.gate()) ++on; }
        q.duty = 1.0f; Motor m2; m2.prepare (sr); m2.startStop (q);
        long on2 = 0; for (long i = 0; i < (long) sr; ++i) { m2.tick (q); if (m2.gate()) ++on2; }
        KOLLA (on < on2 / 5 && on2 < (long) sr, "DUTY: kort puls vänster, nästan hela steget höger men bryts vid varje steg");
    }

    // C styr klockan: höga C-steg ger kortare steg
    {
        Panel q = p; q.mode = Kontinuerligt; q.cTill = CGanger2;
        for (int i = 0; i < kSteps; ++i) q.c[(size_t) i] = (i % 2) ? 0.2f : 0.0f;   // 0 V och 1 V om vartannat
        Motor m; m.prepare (sr); m.startStop (q);
        std::vector<long> t; for (long i = 0; i < (long) (sr * 2); ++i) if (m.tick (q)) t.push_back (i);
        const long d1 = t[2] - t[1], d2 = t[3] - t[2];
        KOLLA (std::abs (d1 * 2 - d2) < 50 || std::abs (d2 * 2 - d1) < 50, "C -> ×2-VOLT: steg med 1 V på C är hälften så långa");
    }

    // FÖLJ DAW: start mitt i ett steg, nästa steg ska komma på rutnätet
    {
        Panel q = p; q.mode = Kontinuerligt;
        Motor m; m.prepare (sr); m.start (q); m.setPhase (0.5);   // halvvägs in i en 1/16
        std::vector<long> t; for (long i = 0; i < (long) sr; ++i) if (m.tick (q)) t.push_back (i);
        KOLLA (t.size() >= 3 && t[0] == 0 && std::abs (t[1] - 3000) <= 2 && std::abs (t[2] - 9000) <= 2, "FÖLJ DAW: start mitt i ett steg, nästa steg på rutnätet");
        m.stop (q);
        KOLLA (! m.isRunning() && kor (m, q, (long) sr).empty(), "FÖLJ DAW: stopp = står helt still");
    }

    // ---------------------------------------------------------------- MASKINHALLEN-EXTRA
    // Allt på standard = exakt som originalet (redan testat ovan). Här testas extrafunktionerna.

    // VÄXEL: rad B fri med längd 5 och 1:1 rör sig mot A (som har 12 steg)
    {
        Panel q = p; q.mode = Kontinuerligt; q.vaxelB = 1; q.langdB = 5;
        Motor m; m.prepare (sr); m.startStop (q);
        std::vector<int> rb; for (long i = 0; i < (long) (sr * 2); ++i) if (m.tick (q)) rb.push_back (m.posRadB (q));
        bool ok = rb.size() == 16; for (size_t i = 0; i < rb.size(); ++i) if (rb[i] != (int) (i % 5)) ok = false;
        KOLLA (ok, "VÄXEL: rad B med längd 5 går 1..5 om och om igen medan A går 12");
        q.vaxelB = 0; Motor m2; m2.prepare (sr); m2.startStop (q);
        bool lika = true; for (long i = 0; i < (long) (sr * 2); ++i) if (m2.tick (q) && m2.posRadB (q) != m2.position() % kSteps) lika = false;
        KOLLA (lika, "VÄXEL LÅST: rad B följer A exakt, som originalet");
        q.vaxelB = 4; q.langdB = 12; Motor m3; m3.prepare (sr); m3.startStop (q);
        std::vector<int> r3; for (long i = 0; i < (long) (sr * 2); ++i) if (m3.tick (q)) r3.push_back (m3.posRadB (q));
        KOLLA (r3.size() == 16 && r3[15] == 7 && r3[1] == 0 && r3[2] == 1, "VÄXEL 1:2: rad B tar ett steg per två A-steg");
    }

    // SLÄP: steg 2 kommer en bit efter, de andra rakt
    {
        Panel q = p; q.mode = Kontinuerligt; q.slap[1] = 1.0f; q.slapPa = true;
        Motor m; m.prepare (sr); m.startStop (q);
        std::vector<long> t; for (long i = 0; i < (long) sr; ++i) if (m.tick (q)) t.push_back (i);
        const long step = 6000;   // 1/16 vid 120 BPM
        KOLLA (t.size() >= 4 && std::abs ((t[1] - t[0]) - (long) (step * 1.45)) < 5 && std::abs ((t[2] - t[0]) - 2 * step) < 5, "SLÄP: steg 2 kommer 45 % av steget efter, steg 3 på rätt plats");
    }

    // FLER KABLAR: steg 4 hoppas över, START/STOP-kabel på steg 7 stoppar
    {
        Panel q = p; q.mode = Kontinuerligt; q.kabel[3] = KStep;
        Motor m; m.prepare (sr); m.startStop (q);
        auto s = kor (m, q, (long) sr);
        bool ok = true; for (int v : s) if (v == 3) ok = false;
        KOLLA (ok && s.size() >= 5 && s[3] == 4, "TRIG OUT 4 till STEP IN: steg 4 hoppas över");
        q.kabel[3] = KIngen; q.kabel[6] = KStartStop;
        Motor m2; m2.prepare (sr); m2.startStop (q);
        auto s2 = kor (m2, q, (long) sr * 2);
        KOLLA (s2.size() == 6 && ! m2.isRunning(), "TRIG OUT 7 till START/STOP IN: stannar när steg 7 nås");
    }

    // SLÄP AV: rakt rutnät även med SLÄP-rattar uppvridna
    {
        Panel q = p; q.mode = Kontinuerligt; for (auto& v : q.slap) v = 1.0f; q.slapPa = false;
        Motor m; m.prepare (sr); m.startStop (q);
        std::vector<long> t; for (long i = 0; i < (long) sr; ++i) if (m.tick (q)) t.push_back (i);
        bool rakt = t.size() >= 8; for (size_t i = 0; i < t.size(); ++i) if (std::abs (t[i] - (long) i * 6000) > 2) rakt = false;
        KOLLA (rakt, "SLÄP AV: alla steg rakt på 1/16, ingen swing");
    }

    // Steg av: ingen gate på steg 3, men sekvensen stegar vidare
    {
        Panel q = p; q.mode = Kontinuerligt; q.stegPa[2] = false;
        Motor m; m.prepare (sr); m.startStop (q);
        int pos3 = 0; bool gate3 = false;
        for (long i = 0; i < (long) sr; ++i) { m.tick (q); if (m.position() == 2) { ++pos3; if (m.gate()) gate3 = true; } }
        KOLLA (pos3 > 0 && ! gate3, "STEG AV: steg 3 nås men ger ingen gate");
    }

    // KALLSTART: ostämd i början, nästan stämd efter två minuter, av = ingen drift alls
    {
        Panel q = p; q.mode = Kontinuerligt; q.kall = 1.0f;
        Motor m; m.prepare (sr); m.startStop (q);
        float maxTidig = 0, maxSen = 0;
        for (long i = 0; i < (long) (sr * 130); ++i)
        {
            m.tick (q);
            const float d = std::fabs (m.drift (q, 0));
            if (i < (long) (sr * 5)) maxTidig = std::max (maxTidig, d);
            if (i > (long) (sr * 120)) maxSen = std::max (maxSen, d);
        }
        q.kall = 0.0f;
        KOLLA (maxTidig > 0.1f && maxSen < 0.05f && m.drift (q, 0) == 0.0f, "KALLSTART: ostämd när den är kall, hittar tonen, av = ingen drift");
    }


    // TID per steg: steg 1 dubbelt så långt, med LÅS TAKT håller varvet ändå 12 vanliga steg
    {
        auto tider = [&] (const Panel& q, long n) { Motor m; m.prepare (sr); m.startStop (q); std::vector<long> t; for (long i = 0; i < n; ++i) if (m.tick (q)) t.push_back (i); return t; };
        Panel q = p; q.mode = Kontinuerligt; q.tidPa = true; q.tidLas = false; q.tid[0] = 1.0f;
        auto t = tider (q, (long) sr * 3);
        KOLLA (t.size() > 13 && std::abs ((t[1] - t[0]) - 12000) < 3 && std::abs ((t[2] - t[1]) - 6000) < 3, "TID: steg 1 på full ratt är dubbelt så långt");
        KOLLA (std::abs ((t[12] - t[0]) - 13 * 6000) < 12, "TID utan LÅS TAKT: varvet blir ett steg längre");
        q.tidLas = true;
        auto u = tider (q, (long) sr * 3);
        KOLLA (u.size() > 13 && std::abs ((u[12] - u[0]) - 12 * 6000) < 12 && (u[1] - u[0]) > (u[2] - u[1]) * 19 / 10, "TID med LÅS TAKT: varvet håller 12 steg, steg 1 är ändå dubbelt så långt som de andra");
        q.tidPa = false;
        auto v = tider (q, (long) sr);
        bool rakt = v.size() >= 8; for (size_t i = 0; i < v.size(); ++i) if (std::abs (v[i] - (long) i * 6000) > 2) rakt = false;
        KOLLA (rakt, "TID AV: rakt rutnät även med vriden TID-ratt");
    }

    // KRYP: rattarna kryper för varje varv men stannar nära, HEM tar tillbaka allt, av = ingenting
    {
        Panel q = p; q.mode = Kontinuerligt; q.kryp = 1.0f;
        Motor m; m.prepare (sr); m.startStop (q);
        float maxKryp = 0, mest = 0;
        for (long i = 0; i < (long) (sr * 60); ++i)
            if (m.tick (q)) for (int k = 0; k < kSteps; ++k) { maxKryp = std::max (maxKryp, std::fabs (m.krypA (k))); mest = std::max (mest, std::fabs (m.krypC (k))); }
        const float tonTak = q.range5 ? 0.002f : 0.01f;
        KOLLA (maxKryp > tonTak * 0.1f && maxKryp <= tonTak + 1e-6f && mest > 0.005f && mest <= 0.0801f, "KRYP: rattarna kryper lite men aldrig långt");
        // tonerna stannar på samma halvton (A kryper under en kvarts halvton vid ±1 V)
        Panel e = q; e.range5 = false; e.kryp = 1.0f; for (int i = 0; i < kSteps; ++i) e.a[i] = 0.5f + (float) (i - 6) / 24.0f;
        Motor me; me.prepare (sr); me.startStop (e);
        bool iSkala = true;
        for (long i = 0; i < (long) (sr * 60); ++i)
            if (me.tick (e)) { const int pos = me.position(); const float v = me.stegA (e, pos) * 12.0f; if (std::lround (v) != (pos % kSteps) - 6) iSkala = false; }
        KOLLA (iSkala, "KRYP: MIDI-tonerna stannar i skalan");
        const float fore = m.stegA (q, 3);
        m.hem();
        KOLLA (m.krypA (3) == 0.0f && std::fabs (m.stegA (q, 3) - Motor::volt (q.a[3], true, q.range5)) < 1e-6f && fore != m.stegA (q, 3), "KRYP: HEM drar tillbaka allt till rattarna");
        Panel r = p; r.mode = Kontinuerligt; r.kryp = 0.0f;
        Motor m2; m2.prepare (sr); m2.startStop (r);
        for (long i = 0; i < (long) (sr * 10); ++i) m2.tick (r);
        bool noll = true; for (int k = 0; k < kSteps; ++k) noll &= m2.krypA (k) == 0.0f && m2.krypB (k) == 0.0f;
        KOLLA (noll, "KRYP av: ingenting rör sig");
    }
    std::printf (fel ? "\n%d FEL\n" : "\nALLT OK\n", fel);
    return fel ? 1 : 0;
}
