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

    // utgångsläge: "Rullande bas" men alla 12 steg (ingen RESET-kabel), så slingan går 12 mot 16
    p.applyPreset (8);
    set ("reset", 0); set ("grund", 33); set ("vard", 1); set ("synk", 1);
    set ("duty", 0.5f); set ("portA", 0.0f);
    const float a0[] = { 0.5f, 0.5f, 1.0f, 0.5f, 0.5f, 0.79f, 0.5f, 0.92f, 0.5f, 0.5f, 0.71f, 0.5f };   // 0 0 +12 0 0 +7 0 +10 0 0 +5 0
    const float b0[] = { 0.25f, 0.4f, 0.62f, 0.35f, 0.3f, 0.55f, 0.28f, 0.7f, 0.3f, 0.45f, 0.6f, 0.33f };
    const float c0[] = { 1.0f, 0.45f, 0.75f, 0.45f, 0.9f, 0.45f, 0.7f, 0.5f, 1.0f, 0.4f, 0.65f, 0.5f };
    for (int i = 0; i < 12; ++i) { set ("a" + String (i + 1), a0[i]); set ("b" + String (i + 1), b0[i]); set ("c" + String (i + 1), c0[i]); set ("slap" + String (i + 1), 0.0f); }
    set ("slapPa", 0); set ("tidPa", 0); set ("tidLas", 1); set ("kryp", 0); set ("vaxelB", 1); set ("langdB", 12);
    p.sattSkala (1.25f);

    const double takt = 4.0 * 60.0 / kBpm;   // 1,905 s
    std::vector<Ramp> ramp;
    std::vector<Steg> steg;
    std::vector<Text> text;
    // 1) 12 steg mot 4/4
    text.push_back ({ 0.0, 5.6, "12 STEPS VS 4/4", "a 12-step loop of 16ths rolls around the bar, lands again every 3 bars" });
    // 2) TID: stegen får egen längd, takten håller
    const double t2 = 3 * takt;
    steg.push_back ({ "tidPa", t2, 1.0f });
    ramp.push_back ({ "tid3", t2 + 0.2, t2 + 1.6, 0.5f, 0.9f });
    ramp.push_back ({ "tid4", t2 + 0.6, t2 + 1.9, 0.5f, 0.18f });
    ramp.push_back ({ "tid8", t2 + 1.2, t2 + 2.6, 0.5f, 0.78f });
    ramp.push_back ({ "tid9", t2 + 1.6, t2 + 3.0, 0.5f, 0.3f });
    ramp.push_back ({ "tid11", t2 + 2.2, t2 + 3.6, 0.5f, 0.85f });
    text.push_back ({ t2, t2 + 3 * takt, "TIME", "every step gets its own length, LOCK keeps the loop the same length" });
    // 3) LÅS av: slingan glider ur takt, filtret (rad B) vrids upp
    const double t3 = 6 * takt;
    steg.push_back ({ "tidLas", t3, 0.0f });
    for (int i = 0; i < 12; ++i) ramp.push_back ({ "b" + String (i + 1), t3 + 0.1 + 0.12 * i, t3 + 2.6 + 0.12 * i, b0[i], std::min (1.0f, b0[i] + 0.3f) });
    text.push_back ({ t3, t3 + 2 * takt, "LOCK OFF", "the loop slides out of the bar and back in on its own" });
    // 4) SLÄP + VÄXEL B: släpande steg och filtret i egen takt
    const double t4 = 8 * takt;
    steg.push_back ({ "slapPa", t4, 1.0f });
    steg.push_back ({ "vaxelB", t4 + 0.4, 2.0f }); steg.push_back ({ "langdB", t4 + 0.4, 7.0f });
    for (int i : { 1, 4, 7, 10 }) ramp.push_back ({ "slap" + String (i + 1), t4 + 0.1 + 0.25 * (i / 3), t4 + 1.6 + 0.25 * (i / 3), 0.0f, 0.55f });
    text.push_back ({ t4, t4 + 2 * takt, "DRAG + GEAR B", "dragged steps, the filter row runs its own 7-step loop at 3:4" });
    // 5) KRYP: rattarna kryper, plus två toner som vrids på riktigt
    const double t5 = 10 * takt;
    ramp.push_back ({ "kryp", t5, t5 + 1.6, 0.0f, 0.85f });
    ramp.push_back ({ "a6", t5 + 1.8, t5 + 2.6, 0.79f, 0.62f });
    ramp.push_back ({ "a11", t5 + 2.8, t5 + 3.5, 0.71f, 0.96f });
    text.push_back ({ t5, t5 + 2.6 * takt, "CREEP", "the knobs creep a little every loop, it never plays the same round twice" });
    // 6) LÅS på igen + HEM
    const double t6 = 12.6 * takt;
    steg.push_back ({ "tidLas", t6, 1.0f });
    text.push_back ({ t6, kLangd + 1.0, "LOCK + HOME", "locks the loop again, in the new phase it slid into" });

    auto smooth = [] (double x) { x = jlimit (0.0, 1.0, x); return x * x * (3.0 - 2.0 * x); };
    auto automation = [&] (double t, bool hemNu)
    {
        for (auto& s : steg) if (t >= s.t && t < s.t + 0.05) set (s.id, s.v);
        for (auto& r : ramp) if (t >= r.t0 - 0.01 && t <= r.t1 + 0.05) set (r.id, r.v0 + (r.v1 - r.v0) * (float) smooth ((t - r.t0) / (r.t1 - r.t0)));
        if (hemNu) p.reqHem.store (true);
    };

    std::unique_ptr<AudioProcessorEditor> ed (p.createEditor());
    ed->resized();
    const int W = 1920, H = 1080;
    const int ew = ed->getWidth(), eh = ed->getHeight();
    std::printf ("panel %dx%d\n", ew, eh);

    Bas bas; Trummor tr;
    const int total = (int) (kLangd * kSr);
    AudioBuffer<float> mix (2, total); mix.clear();
    AudioBuffer<float> blk (2, kBlock);
    Eko eko (kSr * 60.0 / kBpm * 0.75);   // 3/16
    int frame = 0;
    bool hemGjord = false;
    const int sixteenth = (int) std::lround (kSr * 60.0 / kBpm / 4.0);
    for (int s0 = 0; s0 < total; s0 += kBlock)
    {
        const double t = s0 / kSr;
        const bool hem = ! hemGjord && t >= t6 + 0.9; if (hem) hemGjord = true;
        automation (t, hem);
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
                if (m.getChannel() == (int) p.apvts.getRawParameterValue ("kanal")->load())
                {
                    if (m.isNoteOn()) bas.noteOn (m.getNoteNumber(), m.getFloatVelocity());
                    else if (m.isNoteOff()) bas.noteOff();
                    else if (m.isController() && m.getControllerNumber() == 74) bas.cut01 = m.getControllerValue() / 127.0f;
                }
                ++ei;
            }
            // trummor på rutnätet
            if (sp % sixteenth == 0)
            {
                const int64 n16 = sp / sixteenth;
                if (n16 % 4 == 0) tr.kick();
                if (n16 % 4 == 2) tr.hat();
                tr.shaker (n16 % 2 == 1 ? 0.6f : 0.25f);
                if (n16 % 16 == 4 || n16 % 16 == 12) { if (t > 3 * takt) tr.clap(); }
            }
            float l = 0, r = 0, ducka = 1;
            tr.tick (l, r, ducka);
            const float b = bas.tick() * (0.35f + 0.65f * ducka);
            float el, er; eko.tick (b, el, er);
            l += 0.85f * b + el; r += 0.85f * b + er;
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
    for (int c = 0; c < 2; ++c) for (int i = 0; i < total; ++i) { float v = std::tanh (mix.getSample (c, i) * 0.9f); mix.setSample (c, i, v); peak = std::max (peak, std::abs (v)); }
    mix.applyGain (0.89f / std::max (0.01f, peak));
    mix.applyGainRamp (total - (int) (0.9 * kSr), (int) (0.9 * kSr), 1.0f, 0.0f);
    File wav = mapp.getChildFile ("ljud.wav"); wav.deleteFile();
    {
        WavAudioFormat fmt;
        std::unique_ptr<AudioFormatWriter> w (fmt.createWriterFor (new FileOutputStream (wav), kSr, 2, 24, {}, 0));
        w->writeFromAudioSampleBuffer (mix, 0, total);
    }
    std::printf ("skrev %d bildrutor och ljud.wav (%.1f s)\n", frame, kLangd);
}
