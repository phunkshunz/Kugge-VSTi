#pragma once
// Ljudet i KUGGE-videon, byggt av MASKINHALLEN-maskinerna själva:
//   bas, kick och rumble = GRUND-motorn (tests/video/Grund2.h, samma kod som i GRUND),
//   hihat, clap och rim  = BETONG-biblioteket (råa float-filer, konverterade ur BETONG:s FLAC).
// KUGGE spelar basen via sin MIDI: ton (A-raden), filter (B-raden som CC74), betoning (C-raden som velocity).
// Ingen JUCE här, så ljudet kan provlyssnas utan bygget.
#include "video/Grund2.h"
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>
#include <algorithm>

static constexpr double kSr = 48000.0, kBpm = 126.0;

struct Sampel
{
    std::vector<float> d;
    bool ladda (const std::string& fil)
    {
        FILE* f = std::fopen (fil.c_str(), "rb");
        if (f == nullptr) { std::printf ("saknar %s\n", fil.c_str()); return false; }
        std::fseek (f, 0, SEEK_END); const long n = std::ftell (f) / 4; std::fseek (f, 0, SEEK_SET);
        d.resize ((size_t) n); const size_t lasta = std::fread (d.data(), 4, (size_t) n, f); std::fclose (f);
        d.resize (lasta);
        return ! d.empty();
    }
};
struct Spelare
{
    const Sampel* s = nullptr; size_t pos = 0; float v = 0; bool aktiv = false;
    void spela (const Sampel& smp, float vel) { s = &smp; pos = 0; v = vel; aktiv = true; }
    float tick() { if (! aktiv || s == nullptr) return 0.0f; if (pos >= s->d.size()) { aktiv = false; return 0.0f; } return s->d[pos++] * v; }
};

struct Ljud
{
    grund2::Kick kick; grund2::Bass bass; grund2::Rumble rumble; grund2::Params pr;
    Sampel hatSt, hatTat, hatOppen, clap, rim;
    Spelare pSt, pTat, pOppen, pClap, pRim;
    float duckEnv = 0.0f, cut01 = 0.5f;
    bool klapp = false;

    bool prepare (const std::string& mapp)
    {
        kick.prepare ((float) kSr); bass.prepare ((float) kSr); rumble.prepare ((float) kSr);
        pr.kickType = grund2::KPunch; pr.kickLen = 0.5f; pr.kickClick = 0.4f; pr.kickDrive = 0.35f; pr.kickLevel = 0.9f;
        pr.bassType = grund2::BReese; pr.bassLen = 0.25f; pr.bassTone = 0.5f; pr.bassDrive = 0.45f; pr.bassLevel = 0.85f;
        pr.klister = 0.6f; pr.rumble = 0.22f; pr.rumbleLen = 0.45f; pr.rumbleTone = 0.35f; pr.rumbleDrive = 0.5f;
        pr.key = 5;   // F, samma tonart som BETONG-ljuden
        bool ok = hatSt.ladda (mapp + "/H14_Hat_Closed_Crisp.f32");
        ok &= hatTat.ladda (mapp + "/H18_Closed_Tight.f32");
        ok &= hatOppen.ladda (mapp + "/H19_Open_Clean.f32");
        ok &= clap.ladda (mapp + "/C13_Clap_Tight_Room.f32");
        ok &= rim.ladda (mapp + "/P22_Rim_Crack.f32");
        return ok;
    }
    // KUGGE:s MIDI
    void ton (int not_, float vel) { bass.noteOn ((float) not_, 0.55f + 0.45f * vel, false, 0.09f, pr); }
    void tonAv() { bass.noteOff(); }
    void filter (float v01) { cut01 = v01; }
    // rutnätet: n16 = 16-delsnummer
    void steg (long n16)
    {
        const int k = (int) (n16 % 16);
        if (k % 4 == 0) { float hz = grund2::midiHz (24.0f + (float) pr.key); while (hz < 40.f) hz *= 2.f; kick.trigger (hz, k == 0 ? 1.0f : 0.92f, pr); rumble.kickHit(); duckEnv = 1.0f; }
        if (k % 4 == 2) pOppen.spela (hatOppen, 0.42f);
        else pTat.spela (hatTat, (k % 2 == 1) ? 0.32f : 0.16f);
        if (k == 6 || k == 14) pSt.spela (hatSt, 0.28f);
        if (klapp && (k == 4 || k == 12)) pClap.spela (clap, 0.55f);
        if (klapp && k == 11 && (n16 / 16) % 2 == 1) pRim.spela (rim, 0.3f);
    }
    void tick (float& l, float& r)
    {
        pr.bassTone = 0.08f + 0.9f * cut01;             // B-raden öppnar GRUND-basens filter
        const float kRaw = kick.process();
        float bb = bass.process (pr) * pr.bassLevel;
        const float ke = kick.envNow();
        duckEnv = ke > duckEnv ? ke : duckEnv + (ke - duckEnv) * 0.0012f;
        bb *= 1.0f - pr.klister * std::min (1.0f, duckEnv * 1.25f);
        const float rr = rumble.process (kRaw, pr);
        float low = std::tanh ((kRaw + bb + rr) * 0.55f) / 1.1f;
        const float st = pSt.tick(), tat = pTat.tick(), opp = pOppen.tick(), cl = pClap.tick(), ri = pRim.tick();
        l = low + 0.75f * st + 0.6f * tat + 0.55f * opp + 0.65f * cl + 0.5f * ri;
        r = low + 0.6f * st + 0.8f * tat + 0.7f * opp + 0.65f * cl + 0.35f * ri;
    }
};
