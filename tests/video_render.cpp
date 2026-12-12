// KUGGE-video: kör den riktiga maskinen (processor + panel) med rattar som vrids under tiden,
// spelar KUGGE:s MIDI genom en enkel bas och trummor, och skriver ljud + bildrutor.
//   KuggeVideo <mapp>   ->  <mapp>/ljud.wav och <mapp>/f00000.jpg ...
// Allt som syns i panelen är maskinens eget tillstånd: rattarna rör sig för att parametrarna ändras.
#include "../src/PluginEditor.h"
#include "../src/PluginProcessor.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include "video_ljud.h"
using namespace juce;

static constexpr double kFps = 30.0, kLangd = 27.0;
static constexpr int kBlock = 64;

// ---------------------------------------------------------------- värd
struct Head : AudioPlayHead
{
    int64 pos = 0;
    Optional<PositionInfo> getPosition() const override
    {
        PositionInfo i;
        i.setIsPlaying (true); i.setBpm (kBpm); i.setTimeInSamples (pos);
        i.setPpqPosition ((double) pos / kSr * kBpm / 60.0);
        i.setTimeSignature (AudioPlayHead::TimeSignature { 4, 4 });
        return i;
    }
};

// ---------------------------------------------------------------- rattarna över tiden
struct Ramp { String id; double t0, t1; float v0, v1; };
struct Steg { String id; double t; float v; };
struct Text { double t0, t1; String rubrik, rad; };
struct Knapp { double t; std::function<void()> f; bool gjord = false; };
static float tonTill (int semi) { return jlimit (0.0f, 1.0f, 0.5f + (float) semi / 24.0f); }

int main (int argc, char** argv)
{
    ScopedJuceInitialiser_GUI init;
    File mapp (File::getCurrentWorkingDirectory().getChildFile (argc > 1 ? argv[1] : "video"));
    mapp.createDirectory();

    KuggeProcessor p;
    licens::upplast().store (true);
    Head head; p.setPlayHead (&head);
    p.setRateAndBufferSizeDetails (kSr, kBlock); p.prepareToPlay (kSr, kBlock);

    auto prm = [&p] (const String& id) { return p.apvts.getParameter (id); };
    auto set = [&] (const String& id, float v)
    {
        if (auto* q = prm (id))
        {
            const float n = q->convertTo0to1 (v);
            if (std::abs (q->getValue() - n) > 1e-5f) q->setValueNotifyingHost (n);
        }
    };

    // utgångsläge: 8 steg (RESET-kabel från steg 9), steg 1 och 5 tysta så att basen rullar mellan kickarna
    p.applyPreset (8);
    set ("reset", 9); set ("grund", 29); set ("vard", 1); set ("synk", 1);
    set ("duty", 0.45f); set ("portA", 0.0f); set ("portB", 0.0f);
    const int ton[] = { 0, 0, 0, 12, 0, 0, 3, 0, 0, 0, 7, 10 };            // F-moll: grundton, oktav, liten ters, kvint, septima
    const bool pa[] = { false, true, true, true, false, true, true, true, false, true, true, true };
    const float b0[] = { 0.35f, 0.38f, 0.45f, 0.62f, 0.35f, 0.4f, 0.55f, 0.42f, 0.35f, 0.4f, 0.6f, 0.7f };
    const float c0[] = { 0.5f, 1.0f, 0.5f, 0.7f, 0.5f, 1.0f, 0.5f, 0.6f, 0.5f, 1.0f, 0.6f, 0.8f };
    for (int i = 0; i < 12; ++i)
    {
        const String n (i + 1);
        set ("a" + n, jlimit (0.0f, 1.0f, 0.5f + (float) ton[i] / 24.0f)); set ("b" + n, b0[i]); set ("c" + n, c0[i]);
        set ("slap" + n, 0.0f); set ("on" + n, pa[i] ? 1.0f : 0.0f); set ("tid" + n, 0.5f);
    }
    set ("slapPa", 0); set ("tidPa", 0); set ("tidLas", 1); set ("kryp", 0); set ("vaxelB", 1); set ("langdB", 12);
    p.sattSkala (1.25f);

    Ljud lj;
    if (! lj.prepare (argc > 2 ? argv[2] : "ljudfiler")) { std::printf ("hittar inte ljudfilerna\n"); return 1; }

    const double takt = 4.0 * 60.0 / kBpm;   // 1,905 s
    std::vector<Ramp> ramp;
    std::vector<Steg> steg;
    std::vector<Text> text;
    std::vector<Knapp> knappar;
    auto knapp = [&] (double t, std::function<void()> f) { steg.push_back ({ {}, t, 0.0f }); knappar.push_back ({ t, std::move (f) }); };
    // 1) 8 steg, låst mot takten
    text.push_back ({ 0.0, 2 * takt, "8 STEPS", "locked to the bar, the bass rolls between the kicks" });
    // 2) kabeln ur: 12 steg mot 4/4
    const double t2 = 2 * takt;
    steg.push_back ({ "reset", t2, 0.0f });
    text.push_back ({ t2, t2 + 2 * takt, "12 STEPS VS 4/4", "pulled the reset cable: the rests rotate around the kick" });
    // 3) A-raden: tonerna vrids live
    const double t3 = 4 * takt;
    ramp.push_back ({ "a4", t3 + 0.1, t3 + 1.3, tonTill (12), tonTill (3) });
    ramp.push_back ({ "a8", t3 + 0.9, t3 + 2.2, tonTill (0), tonTill (15) });
    ramp.push_back ({ "a12", t3 + 1.8, t3 + 3.2, tonTill (10), tonTill (-2) });
    steg.push_back ({ "on7", t3 + 2.6, 0.0f }); steg.push_back ({ "on3", t3 + 3.0, 0.0f });
    text.push_back ({ t3, t3 + 2 * takt, "ROW A", "turning the note knobs live, switching steps 3 and 7 off" });
    // 4) B-raden: filtret öppnas och stängs
    const double t4 = 6 * takt;
    for (int i = 0; i < 12; ++i) ramp.push_back ({ "b" + String (i + 1), t4 + 0.05 * i, t4 + 1.6 + 0.05 * i, b0[i], 0.95f });
    for (int i = 0; i < 12; ++i) ramp.push_back ({ "b" + String (i + 1), t4 + 2.4 + 0.04 * i, t4 + 3.6 + 0.04 * i, 0.95f, i % 3 == 1 ? 0.8f : 0.2f });
    text.push_back ({ t4, t4 + 2 * takt, "ROW B", "the filter row opens up, then only every third step stays open" });
    // 5) TID + SLÄP, ordentligt
    const double t5 = 8 * takt;
    steg.push_back ({ "tidPa", t5, 1.0f }); steg.push_back ({ "slapPa", t5, 1.0f }); steg.push_back ({ "on7", t5, 1.0f }); steg.push_back ({ "on3", t5, 1.0f });
    for (int i : { 1, 5, 9 })  ramp.push_back ({ "tid" + String (i + 1), t5 + 0.08 * i, t5 + 0.08 * i + 1.0, 0.5f, 0.88f });
    for (int i : { 2, 6, 10 }) ramp.push_back ({ "tid" + String (i + 1), t5 + 0.08 * i, t5 + 0.08 * i + 1.0, 0.5f, 0.2f });
    for (int i : { 3, 7, 11 }) ramp.push_back ({ "slap" + String (i + 1), t5 + 0.5 * takt, t5 + 0.5 * takt + 1.2, 0.0f, 0.65f });
    text.push_back ({ t5, t5 + 2 * takt, "TIME + DRAG", "long, short and dragged steps, LOCK keeps the loop on 12 steps" });
    // 6) SPEED 1/32 en takt
    const double t6 = 10 * takt;
    steg.push_back ({ "speed", t6, (7.0f + 0.5f) / 8.0f }); steg.push_back ({ "speed", t6 + takt, (5.0f + 0.5f) / 8.0f });
    text.push_back ({ t6, t6 + takt, "SPEED 1/32", "one bar at double speed" });
    // 7) SLUMP A: ny melodi med ett tryck
    const double t7 = 11 * takt;
    knapp (t7 + 0.1, [&] { p.slumpa (KuggeProcessor::SlumpA); });
    text.push_back ({ t7, t7 + 2 * takt, "RANDOM A", "one press, a new line from the same scale" });
    // 8) KRYP
    const double t8 = 13 * takt;
    ramp.push_back ({ "kryp", t8, t8 + 0.8, 0.0f, 0.8f });
    text.push_back ({ t8, kLangd + 1.0, "CREEP", "the knobs creep a little every loop, the notes stay in key" });

    auto smooth = [] (double x) { x = jlimit (0.0, 1.0, x); return x * x * (3.0 - 2.0 * x); };
    auto automation = [&] (double t)
    {
        for (auto& s : steg) if (s.id.isNotEmpty() && t >= s.t && t < s.t + 0.003) set (s.id, s.v);
        for (auto& k : knappar) if (! k.gjord && t >= k.t) { k.gjord = true; k.f(); }
        for (auto& r : ramp) if (t >= r.t0 - 0.01 && t <= r.t1 + 0.05) set (r.id, r.v0 + (r.v1 - r.v0) * (float) smooth ((t - r.t0) / (r.t1 - r.t0)));
        lj.klapp = t >= t2;
    };

    std::unique_ptr<AudioProcessorEditor> ed (p.createEditor());
    ed->resized();
    const int W = 1920, H = 1080;
    const int ew = ed->getWidth(), eh = ed->getHeight();
    std::printf ("panel %dx%d\n", ew, eh);

    const int total = (int) (kLangd * kSr);
    AudioBuffer<float> mix (2, total); mix.clear();
    AudioBuffer<float> blk (2, kBlock);
    int frame = 0;
    const int sixteenth = (int) std::lround (kSr * 60.0 / kBpm / 4.0);
    const int kanal = (int) p.apvts.getRawParameterValue ("kanal")->load();
    for (int s0 = 0; s0 < total; s0 += kBlock)
    {
        const double t = s0 / kSr;
        automation (t);
        head.pos = s0;
        blk.clear(); MidiBuffer midi;
        p.processBlock (blk, midi);
        std::vector<std::pair<int, MidiMessage>> ev;
        for (const auto m : midi) ev.push_back ({ m.samplePosition, m.getMessage() });
        size_t ei = 0;
        for (int i = 0; i < kBlock && s0 + i < total; ++i)
        {
            const int64 sp = s0 + i;
            while (ei < ev.size() && ev[ei].first <= i)
            {
                const auto& m = ev[ei].second;
                if (m.getChannel() == kanal)
                {
                    if (m.isNoteOn()) lj.ton (m.getNoteNumber(), m.getFloatVelocity());
                    else if (m.isNoteOff()) lj.tonAv();
                    else if (m.isController() && m.getControllerNumber() == 74) lj.filter (m.getControllerValue() / 127.0f);
                }
                ++ei;
            }
            if (sp % sixteenth == 0) lj.steg ((long) (sp / sixteenth));
            float l, r; lj.tick (l, r);
            mix.setSample (0, (int) sp, l); mix.setSample (1, (int) sp, r);
        }
        // bildrutor
        while (frame / kFps <= (s0 + kBlock) / kSr && frame < (int) (kLangd * kFps))
        {
            const double ft = frame / kFps;
            Image bild (Image::RGB, W, H, true);
            Graphics g (bild);
            g.fillAll (Colour (0xff141414));
            auto panel = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
            const int px = (W - ew) / 2, py = 18;
            g.drawImageAt (panel, px, py);
            // undertext
            auto bar = Rectangle<int> (px, py + eh + 14, ew, H - (py + eh + 14) - 14);
            for (auto& tx : text)
                if (ft >= tx.t0 && ft < tx.t1)
                {
                    const float in = (float) jlimit (0.0, 1.0, (ft - tx.t0) / 0.25), ut = (float) jlimit (0.0, 1.0, (tx.t1 - ft) / 0.25);
                    const float a = std::min (in, ut);
                    g.setColour (Colour (0xffe8731a).withAlpha (a));
                    g.setFont (FontOptions (30.0f, Font::bold));
                    auto rr = bar;
                    g.drawText (tx.rubrik, rr.removeFromLeft (360), Justification::centredLeft);
                    g.setColour (Colour (0xffd8d2c8).withAlpha (a));
                    g.setFont (FontOptions (24.0f));
                    g.drawText (tx.rad, rr, Justification::centredLeft);
                }
            // tona in/ut
            const float fade = (float) std::min (jlimit (0.0, 1.0, ft / 0.4), jlimit (0.0, 1.0, (kLangd - ft) / 0.9));
            if (fade < 1.0f) { g.setColour (Colours::black.withAlpha (1.0f - fade)); g.fillAll(); }
            File f = mapp.getChildFile (String::formatted ("f%05d.jpg", frame));
            f.deleteFile(); FileOutputStream out (f);
            JPEGImageFormat jpg; jpg.setQuality (0.92f); jpg.writeImageToStream (bild, out);
            ++frame;
        }
    }
    // ljud: mjuk klippning, normalisera till -1 dB, tona ut
    float peak = 0;
    for (int c = 0; c < 2; ++c) for (int i = 0; i < total; ++i) peak = std::max (peak, std::abs (mix.getSample (c, i)));
    for (int c = 0; c < 2; ++c) for (int i = 0; i < total; ++i) mix.setSample (c, i, std::tanh (mix.getSample (c, i) / std::max (0.01f, peak) * 1.2f) * 0.88f);
    mix.applyGainRamp (total - (int) (0.9 * kSr), (int) (0.9 * kSr), 1.0f, 0.0f);
    File wav = mapp.getChildFile ("ljud.wav"); wav.deleteFile();
    {
        WavAudioFormat fmt;
        std::unique_ptr<AudioFormatWriter> w (fmt.createWriterFor (new FileOutputStream (wav), kSr, 2, 24, {}, 0));
        w->writeFromAudioSampleBuffer (mix, 0, total);
    }
    std::printf ("skrev %d bildrutor och ljud.wav (%.1f s)\n", frame, kLangd);
}
