#include "PluginEditor.h"
#include <map>

using namespace ArmColours;
using kugge::kSteps;

static const char* kModeNamn[] = { "STEGAT", "KONTINUERLIGT", "EN GÅNG", "STEGAT", "KONTINUERLIGT", "EN GÅNG" };
static const char* kModeTyp[]  = { "3 × 12", "3 × 12", "3 × 12", "1 × 24", "1 × 24", "1 × 24" };

KuggePanel::KuggePanel (KuggeProcessor& p) : proc (p)
{
    setLookAndFeel (&lnf);
    sprak::laddaOm();
    auto& s = proc.apvts;

    // ---------------------------------------------------------------- 3 × 12 rattar
    auto voltText = [this] (bool bipolar) {
        return [this, bipolar] (double v) {
            const bool r5 = proc.apvts.getRawParameterValue ("range5")->load() > 0.5f;
            const float volt = kugge::Motor::volt ((float) v, bipolar, r5);
            return (bipolar && volt > 0.004f ? "+" : "") + juce::String (volt, r5 || ! bipolar ? 1 : 2) + " V";
        };
    };
    for (int i = 0; i < kSteps; ++i)
    {
        kA[(size_t) i].attach (s, "a" + juce::String (i + 1), {});
        kB[(size_t) i].attach (s, "b" + juce::String (i + 1), {});
        kC[(size_t) i].attach (s, "c" + juce::String (i + 1), {});
        kA[(size_t) i].slider.textFromValueFunction = voltText (true);
        kB[(size_t) i].slider.textFromValueFunction = voltText (true);
        kC[(size_t) i].slider.textFromValueFunction = voltText (false);
        kB[(size_t) i].setAccent (cold);
        kC[(size_t) i].setAccent (concrete);
        kD[(size_t) i].attach (s, "slap" + juce::String (i + 1), {});
        kD[(size_t) i].slider.textFromValueFunction = [] (double v) { return v < 0.005 ? juce::String ("-") : juce::String (juce::roundToInt (v * 45.0)) + " %"; };
        kD[(size_t) i].setAccent (sodiumDk);
        kT[(size_t) i].attach (s, "tid" + juce::String (i + 1), {});
        kT[(size_t) i].slider.textFromValueFunction = [] (double v) { return std::abs (v - 0.5) < 0.004 ? juce::String ("1x") : juce::String (std::exp2 ((v - 0.5) * 2.0), 2) + "x"; };
        kT[(size_t) i].setAccent (cold);
        for (auto* k : { &kA[(size_t) i], &kB[(size_t) i], &kC[(size_t) i], &kD[(size_t) i], &kT[(size_t) i] }) addAndMakeVisible (*k);

        auto& t = trigBtn[(size_t) i];
        t.setButtonText ("MIDI");
        t.setClickingTogglesState (true);
        t.setTooltip (sprak::trU ("TRIG OUT som MIDI: steget skickar en egen ton (TRIG-TON + steget) på TRIG-KANAL. Bra till en trummaskin."));
        addAndMakeVisible (t);
        trigAtt[(size_t) i] = std::make_unique<BtnAtt> (s, "t" + juce::String (i + 1), t);

        auto& sb = stegBtn[(size_t) i];
        sb.setButtonText (juce::String (i + 1));
        sb.setClickingTogglesState (true);
        sb.setTooltip (sprak::trU ("STEG PÅ/AV: tänt = steget spelar. Släck det för att tysta steget medan sekvensen går. Spänningen stegar ändå vidare."));
        addAndMakeVisible (sb);
        stegAtt[(size_t) i] = std::make_unique<BtnAtt> (s, "on" + juce::String (i + 1), sb);
    }

    // ---------------------------------------------------------------- klocka, läge, knappar
    speed.attach (s, "speed", juce::String::fromUTF8 ("SPEED"));
    speed.slider.textFromValueFunction = [this] (double v) {
        if (proc.apvts.getRawParameterValue ("synk")->load() > 0.5f) return juce::String (kugge::kSynkNamn[kugge::synkIndex ((float) v)]);
        return juce::String (kugge::friHz ((float) v), 2) + " Hz";
    };
    mode.attach (s, "mode", juce::String::fromUTF8 ("MODE"));
    mode.slider.textFromValueFunction = [] (double v) { return juce::String::charToString ((juce::juce_wchar) ('a' + juce::jlimit (0, 5, juce::roundToInt (v)))); };
    portA.attach (s, "portA", juce::String::fromUTF8 ("PORT-A"));
    portB.attach (s, "portB", juce::String::fromUTF8 ("PORT-B"));
    duty.attach (s, "duty", juce::String::fromUTF8 ("DUTY"));
    lin.attach (s, "lin", juce::String::fromUTF8 ("LIN IN"));
    x2.attach (s, "x2", juce::String::fromUTF8 ("×2 / V"));
    d2.attach (s, "d2", juce::String::fromUTF8 ("÷2 / V"));
    for (auto* k : { &lin, &x2, &d2 }) k->slider.textFromValueFunction = [] (double v) { return juce::String (v, 1) + " V"; };
    grund.attach (s, "grund", juce::String::fromUTF8 ("GRUNDTON"));
    grund.slider.textFromValueFunction = [] (double v) { return juce::MidiMessage::getMidiNoteName (juce::roundToInt (v), true, true, 3); };
    kanal.attach (s, "kanal", juce::String::fromUTF8 ("KANAL"));
    trigNot.attach (s, "trignot", juce::String::fromUTF8 ("TRIG-TON"));
    trigNot.slider.textFromValueFunction = [] (double v) { return juce::MidiMessage::getMidiNoteName (juce::roundToInt (v), true, true, 3); };
    trigKanal.attach (s, "trigkanal", juce::String::fromUTF8 ("TRIG-KANAL"));
    kall.attach (s, "kall", juce::String::fromUTF8 ("KALLSTART"));
    kryp.attach (s, "kryp", juce::String::fromUTF8 ("KRYP"));
    kryp.slider.setTooltip (sprak::trU ("KRYP: rattarna kryper lite för varje varv, som slitna potentiometrar. Mönstret lever utan att du rör det. HEM drar tillbaka allt."));
    vaxB.attach (s, "vaxelB", juce::String::fromUTF8 ("VÄXEL B"));
    vaxC.attach (s, "vaxelC", juce::String::fromUTF8 ("VÄXEL C"));
    langB.attach (s, "langdB", juce::String::fromUTF8 ("LÄNGD B"));
    langC.attach (s, "langdC", juce::String::fromUTF8 ("LÄNGD C"));
    for (auto* k : { &vaxB, &vaxC }) k->slider.textFromValueFunction = [] (double v) { return sprak::trU (kugge::kVaxelNamn[juce::jlimit (0, kugge::kVaxelN - 1, juce::roundToInt (v))]); };
    for (auto* k : { &vaxB, &langB }) k->setAccent (cold);
    for (auto* k : { &vaxC, &langC }) k->setAccent (concrete);
    kall.slider.setTooltip (sprak::trU ("KALLSTART: manualen säger att SQ-10 ska värmas upp i 10 minuter. Här startar KUGGE lite ostämd och hittar tonen efter en halv minut. Ratten = hur gammal och sliten maskinen är."));
    vaxB.slider.setTooltip (sprak::trU ("VÄXEL: släpp rad B från A. LÅST = som originalet. Med ett annat förhållande och en egen LÄNGD rör sig mönstret mot takten."));
    vaxC.slider.setTooltip (sprak::trU ("VÄXEL: släpp rad C från A. LÅST = som originalet. Med ett annat förhållande och en egen LÄNGD rör sig mönstret mot takten."));
    const char* chn[] = { "A", "B", "C", "AB" };
    const char* chnNamn[] = { "A CC", "B CC", "C CC", "A+B CC" };
    for (int k = 0; k < 4; ++k) ccKnob[(size_t) k].attach (s, juce::String ("cc") + chn[k], juce::String::fromUTF8 (chnNamn[k]));

    for (auto* k : { &speed, &mode, &portA, &portB, &duty, &lin, &x2, &d2, &grund, &kanal, &trigNot, &trigKanal,
                     &kall, &kryp, &vaxB, &vaxC, &langB, &langC, &ccKnob[0], &ccKnob[1], &ccKnob[2], &ccKnob[3] })
        addAndMakeVisible (*k);

    startStop.onClick = [this] { proc.reqStartStop.store (true); };
    stepBtn.onClick = [this] { proc.reqStep.store (true); };
    startStop.setTooltip (sprak::trU ("START/STOP: kör sekvensen i klockans takt. Ett tryck till stoppar och nollställer (läge b, c, e, f)."));
    stepBtn.setTooltip (sprak::trU ("STEP: ett steg framåt per tryck. Fungerar i alla lägen."));
    for (auto* b : { &startStop, &stepBtn }) addAndMakeVisible (*b);

    struct T { juce::TextButton* b; const char* id; std::unique_ptr<BtnAtt>* a; const char* tip; };
    for (auto& t : { T { &synk, "synk", &synkAtt, "SYNK PÅ: klockan följer DAW:ens tempo och SPEED väljer steglängd. AV: fri klocka i Hz, som originalet." },
                     T { &range, "range5", &rangeAtt, "RANGE: ±1 V (en oktav åt varje håll) eller ±5 V för kanal A och B." },
                     T { &vard, "vard", &vardAtt, "FÖLJ DAW: sekvensen startar och stoppar med DAW:ens play." },
                     T { &midiSteg, "midisteg", &midiStegAtt, "MIDI STEG: varje MIDI-ton in flyttar sekvensen ett steg, som STEP-ingången på originalet." },
                     T { &navBtn, "nav", &navAtt, "NAV: följ låtmotorn i KOLV, BETONG eller STÄLLVERKET. KUGGE tystnar i intro och break." }
 })
    {
        t.b->setClickingTogglesState (true);
        t.b->setTooltip (sprak::trU (t.tip));
        addAndMakeVisible (*t.b);
        *t.a = std::make_unique<BtnAtt> (s, t.id, *t.b);
    }

    addAndMakeVisible (ctill);
    ctill.setTooltip (sprak::trU ("Kabel från C OUT till en av klockans ingångar: kanal C styr då avståndet mellan stegen."));
    for (int k = 0; k < 4; ++k) addAndMakeVisible (dest[(size_t) k]);

    slapBtn.setButtonText (juce::String::fromUTF8 ("SLÄP"));
    slapBtn.setClickingTogglesState (true);
    slapBtn.setTooltip (sprak::trU ("SLÄP PÅ/AV: av = allt rakt på rutnätet, som originalet. På = SLÄP-raden flyttar stegen lite efter."));
    addAndMakeVisible (slapBtn);
    slapAtt = std::make_unique<BtnAtt> (s, "slapPa", slapBtn);
    tidBtn.setButtonText ("TID");
    tidBtn.setClickingTogglesState (true);
    tidBtn.setTooltip (sprak::trU ("TID PÅ/AV: egen längd på varje steg, från halva till dubbla. Av = alla steg lika långa, som originalet."));
    lasBtn.setButtonText (juce::String::fromUTF8 ("LÅS"));
    lasBtn.setClickingTogglesState (true);
    lasBtn.setTooltip (sprak::trU ("LÅS TAKT: varvet blir lika långt som utan TID, bara stegen inuti skevas. Av = varvet glider mot takten."));
    hemBtn.setButtonText ("HEM");
    hemBtn.setTooltip (sprak::trU ("HEM: allt som krupit går tillbaka till där rattarna står."));
    hemBtn.onClick = [this] { proc.reqHem.store (true); };
    for (auto* b : { &tidBtn, &lasBtn, &hemBtn }) addAndMakeVisible (*b);
    tidAtt = std::make_unique<BtnAtt> (s, "tidPa", tidBtn);
    lasAtt = std::make_unique<BtnAtt> (s, "tidLas", lasBtn);
    startStop.setButtonText ("START / STOP"); stepBtn.setButtonText ("STEP");
    synk.setButtonText ("SYNK"); range.setButtonText ("RANGE 5V"); vard.setButtonText (juce::String::fromUTF8 ("FÖLJ DAW"));
    midiSteg.setButtonText ("MIDI STEG"); navBtn.setButtonText ("NAV");

    // presets och SLUMP
    addAndMakeVisible (presetBox);
    presetBox.onChange = [this] { const int i = presetBox.getSelectedId() - 1; if (i >= 0 && i != proc.currentPreset) proc.applyPreset (i); };
    prevBtn.onClick = [this] { proc.applyPreset ((proc.currentPreset + (int) kugge::presets().size() - 1) % (int) kugge::presets().size()); visaPreset(); };
    nextBtn.onClick = [this] { proc.applyPreset ((proc.currentPreset + 1) % (int) kugge::presets().size()); visaPreset(); };
    diceSlap.setButtonText (juce::String::fromUTF8 ("SLÄP"));
    diceAll.setButtonText ("ALLT");
    diceA.onClick = [this] { proc.slumpa (KuggeProcessor::SlumpA); };
    diceB.onClick = [this] { proc.slumpa (KuggeProcessor::SlumpB); };
    diceC.onClick = [this] { proc.slumpa (KuggeProcessor::SlumpC); };
    diceSlap.onClick = [this] { proc.slumpa (KuggeProcessor::SlumpSlap); };
    diceTid.setButtonText ("TID");
    diceTid.onClick = [this] { proc.slumpa (KuggeProcessor::SlumpTid); };
    diceAll.onClick = [this] { proc.slumpa (KuggeProcessor::SlumpAllt); };
    diceAll.setColour (juce::TextButton::buttonColourId, sodiumDk);
    diceAll.setTooltip (sprak::trU ("SLUMP: nytt mönster i alla rader. Tonerna tas ur en technoskala, så det låter musik direkt."));
    for (auto* b : { &prevBtn, &nextBtn, &diceA, &diceB, &diceC, &diceSlap, &diceTid, &diceAll }) addAndMakeVisible (*b);

    spraket.onClick = [this] { sprak::sattEngelska (! sprak::engelska()); texter(); };
    addAndMakeVisible (spraket);

    texter();
    ctillAtt = std::make_unique<BoxAtt> (s, "ctill", ctill);
    for (int k = 0; k < 4; ++k) destAtt[(size_t) k] = std::make_unique<BoxAtt> (s, juce::String ("dest") + chn[k], dest[(size_t) k]);

    addChildComponent (about);
    addChildComponent (ruta);
    ruta.setVisible (! licens::upplast().load());
    ruta.onUpplast = [this] { repaint(); };
    // bara för skärmdumpen i bygget: visa panelen bakom licensrutan (ljudet är ändå tyst utan nyckel)
    if (juce::SystemStats::getEnvironmentVariable ("KUGGE_SKARMDUMP", {}).isNotEmpty()) ruta.setVisible (false);

    setSize (kW, kH);
    startTimerHz (30);
}

KuggePanel::~KuggePanel() { setLookAndFeel (nullptr); }

void KuggePanel::texter()
{
    auto fyll = [] (juce::ComboBox& cb, std::initializer_list<const char*> items) {
        const int sel = cb.getSelectedItemIndex();
        cb.clear (juce::dontSendNotification);
        int id = 1;
        for (auto* it : items) cb.addItem (sprak::trU (it), id++);
        if (sel >= 0) cb.setSelectedItemIndex (sel, juce::dontSendNotification);
    };
    fyll (ctill, { "C OUT: ingen kabel", "C OUT → LIN IN", "C OUT → ×2 / V", "C OUT → ÷2 / V" });
    for (auto& d : dest) fyll (d, { "AV", "TON", "CC", "BEND", "VEL" });
    for (auto* b : { &synk, &range, &vard, &midiSteg, &navBtn, &slapBtn, &tidBtn, &lasBtn, &hemBtn, &startStop, &stepBtn })
    {
        static std::map<juce::Button*, juce::String> orig;
        if (orig.find (b) == orig.end()) orig[b] = b->getButtonText();
        b->setButtonText (sprak::tr (orig[b]));
    }
    for (auto& t : trigBtn) t.setButtonText ("MIDI");
    diceAll.setButtonText (sprak::trU ("ALLT"));
    diceSlap.setButtonText (sprak::trU ("SLÄP"));
    diceTid.setButtonText (sprak::trU ("TID"));
    presetBox.clear (juce::dontSendNotification);
    {
        juce::String grupp;
        const auto& ps = kugge::presets();
        for (int i = 0; i < (int) ps.size(); ++i)
        {
            const auto g = juce::String::fromUTF8 (ps[(size_t) i].grupp);
            if (g != grupp) { presetBox.addSectionHeading (g); grupp = g; }
            presetBox.addItem (juce::String::fromUTF8 (ps[(size_t) i].namn), i + 1);
        }
    }
    visaPreset();
    ruta.texter();
    repaint();
}

// ---------------------------------------------------------------- layout
void KuggePanel::resized()
{
    auto r = getLocalBounds();
    header = r.removeFromTop (50);
    spraket.setBounds (header.getRight() - 78, 15, 60, 20);
    logoYta = header.withWidth (300);
    r.reduce (12, 6);

    bottom = r.removeFromBottom (186);
    r.removeFromBottom (10);
    left = r.removeFromLeft (238);
    r.removeFromLeft (10);
    rows = r;

    // vänster: klocka och läge
    {
        auto c = left.reduced (12, 30);
        auto top = c.removeFromTop (92);
        speed.setBounds (top.removeFromLeft (100));
        mode.setBounds (top.removeFromRight (100));
        c.removeFromTop (30);
        {
            auto sl = c.removeFromTop (24);
            synk.setBounds (sl.removeFromLeft (100));
            navBtn.setBounds (sl.removeFromRight (90));
        }
        c.removeFromTop (8);
        auto knappar = c.removeFromTop (44);
        startStop.setBounds (knappar.removeFromLeft (knappar.getWidth() * 3 / 5).reduced (2));
        stepBtn.setBounds (knappar.reduced (2));
        c.removeFromTop (8);
        auto k3 = c.removeFromTop (80);
        const int w = k3.getWidth() / 3;
        portA.setBounds (k3.removeFromLeft (w));
        portB.setBounds (k3.removeFromLeft (w));
        duty.setBounds (k3);
        c.removeFromTop (6);
        auto k4 = c.removeFromTop (70);
        const int w4 = k4.getWidth() / 4;
        vaxB.setBounds (k4.removeFromLeft (w4)); langB.setBounds (k4.removeFromLeft (w4));
        vaxC.setBounds (k4.removeFromLeft (w4)); langC.setBounds (k4);
    }

    // höger: CH-A, CH-B, CH-C och TRIG OUT
    {
        auto c = rows.reduced (10, 8);
        c.removeFromLeft (52);                       // kanalnamnen
        const int cw = c.getWidth() / kSteps;
        auto rowA = c.removeFromTop (100), rowB = c.removeFromTop (100), rowC = c.removeFromTop (86), rowD = c.removeFromTop (76), rowT = c.removeFromTop (kTidH);
        slapBtn.setBounds (rowD.getX() - 52, rowD.getY() + 50, 46, 18);
        tidBtn.setBounds (rowT.getX() - 52, rowT.getY() + 22, 46, 18);
        lasBtn.setBounds (rowT.getX() - 52, rowT.getY() + 43, 46, 18);
        auto trig = c;
        for (int i = 0; i < kSteps; ++i)
        {
            auto col = [&] (juce::Rectangle<int> row, int topSkip) { return row.withX (row.getX() + i * cw).withWidth (cw).withTrimmedTop (topSkip).reduced (3, 0); };
            stegBtn[(size_t) i].setBounds (rowA.withX (rowA.getX() + i * cw).withWidth (cw).withHeight (16).reduced (cw / 2 - 15, 0));
            kA[(size_t) i].setBounds (col (rowA, 18));
            kB[(size_t) i].setBounds (col (rowB, 18));
            kC[(size_t) i].setBounds (col (rowC, 4));
            kD[(size_t) i].setBounds (col (rowD, 8).reduced (4, 0));
            kT[(size_t) i].setBounds (col (rowT, 2).reduced (6, 0));
            auto t = trig.withX (trig.getX() + i * cw).withWidth (cw);
            trigBtn[(size_t) i].setBounds (t.removeFromBottom (22).reduced (6, 1));
        }
    }

    // nederkant: klockingångar, MIDI ut, röst
    {
        auto c = bottom;
        klockaYta = c.removeFromLeft (320); c.removeFromLeft (10);
        presetYta = c.removeFromRight (385); c.removeFromRight (10);
        utYta = c;

        auto k = klockaYta.reduced (12, 28);
        auto kr = k.removeFromTop (70);
        const int kw = kr.getWidth() / 3;
        lin.setBounds (kr.removeFromLeft (kw)); x2.setBounds (kr.removeFromLeft (kw)); d2.setBounds (kr);
        k.removeFromTop (6);
        ctill.setBounds (k.removeFromTop (24));
        k.removeFromTop (6);
        auto bl = k.removeFromTop (24);
        const int bw = bl.getWidth() / 3;
        range.setBounds (bl.removeFromLeft (bw).reduced (2, 0));
        vard.setBounds (bl.removeFromLeft (bw).reduced (2, 0));
        midiSteg.setBounds (bl.reduced (2, 0));

        auto u = utYta.reduced (12, 28);
        auto uTop = u.removeFromTop (24);
        const int uw = uTop.getWidth() / 8;
        for (int i = 0; i < 4; ++i) dest[(size_t) i].setBounds (uTop.withX (uTop.getX() + i * uw).withWidth (uw).reduced (2, 0));
        u.removeFromTop (6);
        auto uk = u.removeFromTop (66);
        for (int i = 0; i < 4; ++i) ccKnob[(size_t) i].setBounds (uk.withX (uk.getX() + i * uw).withWidth (uw));
        auto uk2 = uk.withX (uk.getX() + 4 * uw).withWidth (4 * uw);
        // grundton, kanal och trig ligger till höger, under en egen rubrik
        auto uTop2 = uTop.withX (uTop.getX() + 4 * uw).withWidth (4 * uw);
        (void) uTop2;
        for (auto* kn : { &grund, &kanal, &trigNot, &trigKanal }) { kn->setBounds (uk2.removeFromLeft (uw)); }

        auto rr = presetYta.reduced (12, 28);
        auto pl = rr.removeFromTop (26);
        prevBtn.setBounds (pl.removeFromLeft (28)); pl.removeFromLeft (4);
        nextBtn.setBounds (pl.removeFromRight (28)); pl.removeFromRight (4);
        presetBox.setBounds (pl);
        rr.removeFromTop (12);
        auto under = rr;
        kall.setBounds (under.removeFromRight (72));
        {
            auto kc = under.removeFromRight (72);
            kryp.setBounds (kc.removeFromTop (kc.getHeight() - 22));
            hemBtn.setBounds (kc.removeFromTop (20).reduced (10, 0));
        }
        under.removeFromRight (6);
        slumpYta = under.withTrimmedTop (0);
        auto d1 = under.removeFromTop (14); (void) d1;   // rubriken SLUMP
        auto d2 = under.removeFromTop (30);
        const int dw = d2.getWidth() / 4;
        for (auto* b : { &diceA, &diceB, &diceC, &diceSlap }) b->setBounds (d2.removeFromLeft (dw).reduced (2, 0));
        under.removeFromTop (6);
        auto d3 = under.removeFromTop (30);
        diceTid.setBounds (d3.removeFromLeft (dw).reduced (2, 0));
        diceAll.setBounds (d3.reduced (2, 0));
    }

    about.setBounds (getLocalBounds());
    ruta.setBounds (getLocalBounds());
}

juce::Rectangle<float> KuggePanel::jack (int i) const
{
    auto c = rows.reduced (10, 8);
    c.removeFromLeft (52);
    const int cw = c.getWidth() / kSteps;
    c.removeFromTop (kRaderH);
    auto t = c.withX (c.getX() + i * cw).withWidth (cw).withTrimmedBottom (24);
    return t.toFloat().withSizeKeepingCentre (22.0f, 22.0f);
}

// Ingångarna sitter i en liten kolumn till vänster om TRIG OUT: RESET IN, STEP IN, START/STOP IN
juce::Rectangle<float> KuggePanel::inJack (int k) const
{
    auto c = rows.reduced (10, 8);
    const float top = (float) c.getY() + (float) kRaderH + 2.0f;
    return juce::Rectangle<float> ((float) c.getX() + 30.0f, top + (float) k * 23.0f, 16.0f, 16.0f);
}

void KuggePanel::satt (const juce::String& id, int v)
{
    if (auto* prm = proc.apvts.getParameter (id))
    {
        prm->beginChangeGesture(); prm->setValueNotifyingHost (prm->convertTo0to1 ((float) v)); prm->endChangeGesture();
    }
}

// ---------------------------------------------------------------- ritning
static void drawJack (juce::Graphics& g, juce::Rectangle<float> r, bool patched)
{
    g.setColour (juce::Colour (0xff0b0c0d));
    g.fillEllipse (r);
    g.setColour (patched ? sodium : line2);
    g.drawEllipse (r.reduced (0.5f), 1.6f);
    g.setColour (juce::Colour (0xff2a2d30));
    g.fillEllipse (r.reduced (6.0f));
}

void KuggePanel::paint (juce::Graphics& g)
{
    g.fillAll (ground);

    // huvud: namn och varningsrand
    {
        auto h = header.reduced (16, 0);
        g.setColour (sodium);
        g.setFont (juce::FontOptions (34.0f, juce::Font::bold).withHorizontalScale (0.82f));
        g.drawText ("KUGGE", h.removeFromLeft (124), juce::Justification::centredLeft);
        g.setColour (muted);
        g.setFont (juce::FontOptions (10.5f));
        g.drawText (sprak::trU ("SEKVENSER · SQ-10 STIL · MASKINHALLEN"), h.removeFromLeft (360), juce::Justification::centredLeft);
        auto stripe = juce::Rectangle<float> ((float) getWidth() - 360.0f, 18.0f, 250.0f, 14.0f);
        g.saveState();
        g.reduceClipRegion (stripe.toNearestInt());
        for (float x = stripe.getX() - 20.0f; x < stripe.getRight(); x += 20.0f)
        {
            juce::Path pth;
            pth.addQuadrilateral (x, stripe.getBottom(), x + 10.0f, stripe.getY(), x + 20.0f, stripe.getY(), x + 10.0f, stripe.getBottom());
            g.setColour (sodium.withAlpha (0.85f));
            g.fillPath (pth);
        }
        g.restoreState();
    }

    drawPanel (g, left, juce::String::fromUTF8 ("KLOCKA"), sprak::trU ("SQ-10"));
    drawPanel (g, rows, juce::String::fromUTF8 ("SEKVENS"), {});
    drawPanel (g, klockaYta, juce::String::fromUTF8 ("KLOCKA IN"), "");
    drawPanel (g, utYta, juce::String::fromUTF8 ("MIDI UT"), "");
    drawPanel (g, presetYta, juce::String::fromUTF8 ("PRESETS"), {});
    g.setColour (muted);
    g.setFont (juce::FontOptions (9.5f, juce::Font::bold));
    { auto sy = slumpYta; g.drawText (sprak::trU ("SLUMP"), sy.removeFromTop (12).translated (2, 0), juce::Justification::centredLeft); }

    const int pos = proc.livePos.load();
    const int m = (int) proc.apvts.getRawParameterValue ("mode")->load();
    const bool ser = kugge::serie (m);

    // läget i klartext under ratten
    {
        auto c = left.reduced (12, 30);
        auto t = c.removeFromTop (92).removeFromBottom (0);
        auto under = juce::Rectangle<int> (left.getX() + 12, t.getBottom() + 2, left.getWidth() - 24, 26);
        g.setColour (text);
        g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
        g.drawText (sprak::trU (kModeNamn[juce::jlimit (0, 5, m)]), under.removeFromTop (14), juce::Justification::centredRight);
        g.setColour (muted);
        g.setFont (juce::FontOptions (10.0f));
        g.drawText (sprak::trU (kModeTyp[juce::jlimit (0, 5, m)]) + (ser ? sprak::trU ("  ·  A + B I SERIE") : juce::String()), under, juce::Justification::centredRight);

        // klock-lampan blinkar i stegets takt
        auto led = juce::Rectangle<float> ((float) speed.getRight() - 14.0f, (float) speed.getY() + 2.0f, 8.0f, 8.0f);
        const bool on = proc.liveGate.load();
        g.setColour (on ? sodium : juce::Colour (0xff3a2a1c));
        g.fillEllipse (led);
    }

    // kanalnamn och steglampor
    {
        auto c = rows.reduced (10, 8);
        auto names = c.removeFromLeft (52);
        const int cw = c.getWidth() / kSteps;
        const char* nm[] = { "CH-A", "CH-B", "CH-C", "SLÄP", "" };
        const int ys[] = { 0, 100, 200, 286, 362 };
        const int hs[] = { 100, 100, 86, 76, kTidH };
        for (int r = 0; r < 5; ++r)
        {
            g.setColour (r == 0 ? sodium : r == 1 ? cold : r == 2 ? concrete : r == 3 ? sodiumDk : cold);
            g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
            g.drawText (sprak::trU (nm[r]), names.withY (c.getY() + ys[r]).withHeight (hs[r]), juce::Justification::centredLeft);
        }
        // ingångarna: RESET IN, STEP IN, START/STOP IN
        const char* in[] = { "RST", "STEP", "S/S" };
        for (int k = 0; k < 3; ++k)
        {
            auto j = inJack (k);
            g.setColour (muted);
            g.setFont (juce::FontOptions (8.5f, juce::Font::bold));
            g.drawText (in[k], juce::Rectangle<float> ((float) names.getX(), j.getY(), 28.0f, j.getHeight()), juce::Justification::centredLeft);
        }
        for (int i = 0; i < kSteps; ++i)
        {
            const float x = (float) (c.getX() + i * cw) + cw * 0.5f;
            g.setColour (muted);
            g.setFont (juce::FontOptions (9.5f));

            const bool litA = pos >= 0 && (ser ? pos == i : pos % kSteps == i);
            const bool friB = ! ser && proc.apvts.getRawParameterValue ("vaxelB")->load() > 0.5f;
            const bool litB = pos >= 0 && (ser ? pos == i + kSteps : (friB ? proc.livePosB.load() == i : pos % kSteps == i));
            auto ledA = juce::Rectangle<float> (x + 18.0f, (float) c.getY() + 4.0f, 7.0f, 7.0f);
            auto ledB = ledA.withY ((float) c.getY() + 101.0f);
            g.setColour (litA ? sodium : juce::Colour (0xff3a2a1c)); g.fillEllipse (ledA);
            g.setColour (litB ? cold : juce::Colour (0xff1c3236)); g.fillEllipse (ledB);
            const bool friC = proc.apvts.getRawParameterValue ("vaxelC")->load() > 0.5f;
            const bool litC = pos >= 0 && (friC ? proc.livePosC.load() == i : pos % kSteps == i);
            auto ledC = ledA.withY ((float) c.getY() + 201.0f);
            g.setColour (litC ? concrete : juce::Colour (0xff2c2b28)); g.fillEllipse (ledC);
        }
    }

    // TRIG OUT-jack och RESET IN
    const int reset = (int) proc.apvts.getRawParameterValue ("reset")->load();
    bool anyStep = false, anySS = false;
    for (int i = 0; i < kSteps; ++i)
    {
        const int kab = (int) proc.apvts.getRawParameterValue ("k" + juce::String (i + 1))->load();
        anyStep |= kab == kugge::KStep; anySS |= kab == kugge::KStartStop;
        drawJack (g, jack (i), reset == i + 1 || kab != 0);
    }
    drawJack (g, inJack (0), reset > 0);
    drawJack (g, inJack (1), anyStep);
    drawJack (g, inJack (2), anySS);
}

void KuggePanel::paintOverChildren (juce::Graphics& g)
{
    // patchkabeln: TRIG OUT från steget till RESET IN, hänger lite som en riktig kabel
    if (about.isVisible() || ruta.isVisible()) return;
    // avstängda steg: kolumnen tonas ner
    {
        auto c = rows.reduced (10, 8);
        c.removeFromLeft (52);
        const int cw = c.getWidth() / kSteps;
        for (int i = 0; i < kSteps; ++i)
            if (proc.apvts.getRawParameterValue ("on" + juce::String (i + 1))->load() < 0.5f)
            {
                g.setColour (ground.withAlpha (0.62f));
                g.fillRect (juce::Rectangle<int> (c.getX() + i * cw + 2, c.getY() + 18, cw - 4, kRaderH - 18));
            }
    }
    auto kabel = [&g] (juce::Point<float> a, juce::Point<float> b, juce::Colour col) {
        const float sag = 10.0f + std::abs (a.x - b.x) * 0.025f;
        juce::Path cable;
        cable.startNewSubPath (a);
        cable.cubicTo (a.x, a.y + sag, b.x, b.y + sag, b.x, b.y);
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.strokePath (cable, juce::PathStrokeType (5.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded), juce::AffineTransform::translation (0, 3.0f));
        g.setColour (col);
        g.strokePath (cable, juce::PathStrokeType (3.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        for (auto pt : { a, b })
        {
            g.setColour (col.darker (0.35f));
            g.fillEllipse (juce::Rectangle<float> (11.0f, 11.0f).withCentre (pt));
            g.setColour (juce::Colour (0xff111213));
            g.fillEllipse (juce::Rectangle<float> (4.0f, 4.0f).withCentre (pt));
        }
    };
    const int reset = (int) proc.apvts.getRawParameterValue ("reset")->load();
    for (int i = 0; i < kSteps; ++i)
    {
        const int kab = (int) proc.apvts.getRawParameterValue ("k" + juce::String (i + 1))->load();
        if (kab == kugge::KStep) kabel (jack (i).getCentre(), inJack (1).getCentre(), cold);
        if (kab == kugge::KStartStop) kabel (jack (i).getCentre(), inJack (2).getCentre(), concrete);
    }
    if (reset > 0) kabel (jack (reset - 1).getCentre(), inJack (0).getCentre(), sodium);
}

// ---------------------------------------------------------------- mus
void KuggePanel::mouseDown (const juce::MouseEvent& e)
{
    const auto p = e.position;
    if (logoYta.contains (e.getPosition())) { about.setVisible (true); about.toFront (false); return; }
    const int reset = (int) proc.apvts.getRawParameterValue ("reset")->load();
    auto kabelId = [] (int i) { return "k" + juce::String (i + 1); };

    // klick på en ingång drar ur alla kablar till den
    for (int k = 0; k < 3; ++k)
        if (inJack (k).expanded (5.0f).contains (p))
        {
            if (k == 0) satt ("reset", 0);
            else for (int i = 0; i < kSteps; ++i) if ((int) proc.apvts.getRawParameterValue (kabelId (i))->load() == k) satt (kabelId (i), 0);
            repaint(); return;
        }

    for (int i = 0; i < kSteps; ++i)
        if (jack (i).expanded (6.0f).contains (p))
        {
            if (! e.mods.isPopupMenu())
            {
                satt ("reset", reset == i + 1 ? 0 : i + 1);   // klick = kabel till RESET IN, klick igen = dra ur den
                repaint(); return;
            }
            // högerklick: välj vart kabeln från detta TRIG OUT ska gå
            const int kab = (int) proc.apvts.getRawParameterValue (kabelId (i))->load();
            juce::PopupMenu menu;
            menu.addSectionHeader (sprak::trU ("TRIG OUT ") + juce::String (i + 1));
            menu.addItem (1, sprak::trU ("Till RESET IN (kortare slinga)"), true, reset == i + 1);
            menu.addItem (2, sprak::trU ("Till STEP IN (hoppa över steget)"), true, kab == kugge::KStep);
            menu.addItem (3, sprak::trU ("Till START/STOP IN (stanna här)"), true, kab == kugge::KStartStop);
            menu.addSeparator();
            menu.addItem (4, sprak::trU ("Dra ur kabeln"));
            menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition(),
                [this, i, reset, kabelId] (int r) {
                    if (r == 1) { satt ("reset", i + 1); satt (kabelId (i), 0); }
                    if (r == 2) { satt (kabelId (i), kugge::KStep); if (reset == i + 1) satt ("reset", 0); }
                    if (r == 3) { satt (kabelId (i), kugge::KStartStop); if (reset == i + 1) satt ("reset", 0); }
                    if (r == 4) { satt (kabelId (i), 0); if (reset == i + 1) satt ("reset", 0); }
                    repaint();
                });
            return;
        }
}

void KuggePanel::timerCallback()
{
    const int pos = proc.livePos.load();
    const bool run = proc.liveRunning.load();
    if (pos != lastPos || run != lastRun || proc.liveGate.load()) { lastPos = pos; lastRun = run; repaint (left); repaint (rows); }
    startStop.setToggleState (run, juce::dontSendNotification);
}

void KuggePanel::visaPreset()
{
    presetBox.setSelectedId (proc.currentPreset + 1, juce::dontSendNotification);
}
