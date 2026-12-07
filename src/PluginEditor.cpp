#include "PluginEditor.h"
#include <map>

using namespace ArmColours;
using kugge::kSteps;

static const char* kModeNamn[] = { "STEGAT", "KONTINUERLIGT", "EN GÅNG", "STEGAT", "KONTINUERLIGT", "EN GÅNG" };
static const char* kModeTyp[]  = { "3 × 12", "3 × 12", "3 × 12", "1 × 24", "1 × 24", "1 × 24" };

KuggeEditor::KuggeEditor (KuggeProcessor& p) : AudioProcessorEditor (&p), proc (p)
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
        for (auto* k : { &kA[(size_t) i], &kB[(size_t) i], &kC[(size_t) i] }) addAndMakeVisible (*k);

        auto& t = trigBtn[(size_t) i];
        t.setButtonText ("MIDI");
        t.setClickingTogglesState (true);
        t.setTooltip ("TRIG OUT som MIDI: steget skickar en egen ton (TRIG-TON + steget) på TRIG-KANAL. Bra till en trummaskin.");
        addAndMakeVisible (t);
        trigAtt[(size_t) i] = std::make_unique<BtnAtt> (s, "t" + juce::String (i + 1), t);
    }

    // ---------------------------------------------------------------- klocka, läge, knappar
    speed.attach (s, "speed", "SPEED");
    speed.slider.textFromValueFunction = [this] (double v) {
        if (proc.apvts.getRawParameterValue ("synk")->load() > 0.5f) return juce::String (kugge::kSynkNamn[kugge::synkIndex ((float) v)]);
        return juce::String (kugge::friHz ((float) v), 2) + " Hz";
    };
    mode.attach (s, "mode", "MODE");
    mode.slider.textFromValueFunction = [] (double v) { return juce::String::charToString ((juce::juce_wchar) ('a' + juce::jlimit (0, 5, juce::roundToInt (v)))); };
    portA.attach (s, "portA", "PORT-A");
    portB.attach (s, "portB", "PORT-B");
    duty.attach (s, "duty", "DUTY");
    lin.attach (s, "lin", "LIN IN");
    x2.attach (s, "x2", "×2 / V");
    d2.attach (s, "d2", "÷2 / V");
    for (auto* k : { &lin, &x2, &d2 }) k->slider.textFromValueFunction = [] (double v) { return juce::String (v, 1) + " V"; };
    grund.attach (s, "grund", "GRUNDTON");
    grund.slider.textFromValueFunction = [] (double v) { return juce::MidiMessage::getMidiNoteName (juce::roundToInt (v), true, true, 3); };
    kanal.attach (s, "kanal", "KANAL");
    trigNot.attach (s, "trignot", "TRIG-TON");
    trigNot.slider.textFromValueFunction = [] (double v) { return juce::MidiMessage::getMidiNoteName (juce::roundToInt (v), true, true, 3); };
    trigKanal.attach (s, "trigkanal", "TRIG-KANAL");
    vag.attach (s, "vag", "SÅG / FYRKANT");
    cut.attach (s, "cut", "CUTOFF");
    reso.attach (s, "reso", "PEAK");
    bcut.attach (s, "bcut", "B → FILTER");
    cvol.attach (s, "cvol", "C → VCA");
    vol.attach (s, "vol", "VOLYM");
    const char* chn[] = { "A", "B", "C", "AB" };
    const char* chnNamn[] = { "A CC", "B CC", "C CC", "A+B CC" };
    for (int k = 0; k < 4; ++k) ccKnob[(size_t) k].attach (s, juce::String ("cc") + chn[k], chnNamn[k]);

    for (auto* k : { &speed, &mode, &portA, &portB, &duty, &lin, &x2, &d2, &grund, &kanal, &trigNot, &trigKanal,
                     &vag, &cut, &reso, &bcut, &cvol, &vol, &ccKnob[0], &ccKnob[1], &ccKnob[2], &ccKnob[3] })
        addAndMakeVisible (*k);

    startStop.onClick = [this] { proc.reqStartStop.store (true); };
    stepBtn.onClick = [this] { proc.reqStep.store (true); };
    startStop.setTooltip ("START/STOP: kör sekvensen i klockans takt. Ett tryck till stoppar och nollställer (läge b, c, e, f).");
    stepBtn.setTooltip ("STEP: ett steg framåt per tryck. Fungerar i alla lägen.");
    for (auto* b : { &startStop, &stepBtn }) addAndMakeVisible (*b);

    struct T { juce::TextButton* b; const char* id; std::unique_ptr<BtnAtt>* a; const char* tip; };
    for (auto& t : { T { &synk, "synk", &synkAtt, "SYNK PÅ: klockan följer DAW:ens tempo och SPEED väljer steglängd. AV: fri klocka i Hz, som originalet." },
                     T { &range, "range5", &rangeAtt, "RANGE: ±1 V (en oktav åt varje håll) eller ±5 V för kanal A och B." },
                     T { &vard, "vard", &vardAtt, "FÖLJ DAW: sekvensen startar och stoppar med DAW:ens play." },
                     T { &midiSteg, "midisteg", &midiStegAtt, "MIDI STEG: varje MIDI-ton in flyttar sekvensen ett steg, som STEP-ingången på originalet." },
                     T { &rost, "rost", &rostAtt, "RÖST: den inbyggda synten. A styr tonen, B filtret, C volymen. Stäng av när du skickar MIDI till en egen synt." } })
    {
        t.b->setClickingTogglesState (true);
        t.b->setTooltip (t.tip);
        addAndMakeVisible (*t.b);
        *t.a = std::make_unique<BtnAtt> (s, t.id, *t.b);
    }

    addAndMakeVisible (ctill);
    ctill.setTooltip ("Kabel från C OUT till en av klockans ingångar: kanal C styr då avståndet mellan stegen.");
    for (int k = 0; k < 4; ++k) addAndMakeVisible (dest[(size_t) k]);

    spraket.onClick = [this] { sprak::sattEngelska (! sprak::engelska()); texter(); };
    addAndMakeVisible (spraket);

    texter();
    ctillAtt = std::make_unique<BoxAtt> (s, "ctill", ctill);
    for (int k = 0; k < 4; ++k) destAtt[(size_t) k] = std::make_unique<BoxAtt> (s, juce::String ("dest") + chn[k], dest[(size_t) k]);

    addChildComponent (about);
    addAndMakeVisible (ruta);
    ruta.onUpplast = [this] { repaint(); };
    // bara för skärmdumpen i bygget: visa panelen bakom licensrutan (ljudet är ändå tyst utan nyckel)
    if (juce::SystemStats::getEnvironmentVariable ("KUGGE_SKARMDUMP", {}).isNotEmpty()) ruta.setVisible (false);

    setSize (1210, 640);
    startTimerHz (30);
}

KuggeEditor::~KuggeEditor() { setLookAndFeel (nullptr); }

void KuggeEditor::texter()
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
    for (auto* b : { &synk, &range, &vard, &midiSteg, &rost, &startStop, &stepBtn })
    {
        static std::map<juce::Button*, juce::String> orig;
        if (orig.find (b) == orig.end()) orig[b] = b->getButtonText();
        b->setButtonText (sprak::tr (orig[b]));
    }
    for (auto& t : trigBtn) t.setButtonText ("MIDI");
    ruta.texter();
    repaint();
}

// ---------------------------------------------------------------- layout
void KuggeEditor::resized()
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
        synk.setBounds (c.removeFromTop (24).withSizeKeepingCentre (100, 24).withX (c.getX()));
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
    }

    // höger: CH-A, CH-B, CH-C och TRIG OUT
    {
        auto c = rows.reduced (10, 8);
        c.removeFromLeft (52);                       // kanalnamnen
        const int cw = c.getWidth() / kSteps;
        auto rowA = c.removeFromTop (100), rowB = c.removeFromTop (100), rowC = c.removeFromTop (86);
        auto trig = c;
        for (int i = 0; i < kSteps; ++i)
        {
            auto col = [&] (juce::Rectangle<int> row, int topSkip) { return row.withX (row.getX() + i * cw).withWidth (cw).withTrimmedTop (topSkip).reduced (3, 0); };
            kA[(size_t) i].setBounds (col (rowA, 18));
            kB[(size_t) i].setBounds (col (rowB, 18));
            kC[(size_t) i].setBounds (col (rowC, 4));
            auto t = trig.withX (trig.getX() + i * cw).withWidth (cw);
            trigBtn[(size_t) i].setBounds (t.removeFromBottom (22).reduced (6, 1));
        }
    }

    // nederkant: klockingångar, MIDI ut, röst
    {
        auto c = bottom;
        klockaYta = c.removeFromLeft (320); c.removeFromLeft (10);
        rostYta = c.removeFromRight (380); c.removeFromRight (10);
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

        auto rr = rostYta.reduced (12, 28);
        rost.setBounds (rostYta.getRight() - 84, rostYta.getY() + 6, 72, 20);
        auto r1 = rr.removeFromTop (62);
        const int rw = r1.getWidth() / 3;
        vag.setBounds (r1.removeFromLeft (rw)); cut.setBounds (r1.removeFromLeft (rw)); reso.setBounds (r1);
        rr.removeFromTop (6);
        auto r2 = rr.removeFromTop (62);
        bcut.setBounds (r2.removeFromLeft (rw)); cvol.setBounds (r2.removeFromLeft (rw)); vol.setBounds (r2);
    }

    about.setBounds (getLocalBounds());
    ruta.setBounds (getLocalBounds());
}

juce::Rectangle<float> KuggeEditor::jack (int i) const
{
    auto c = rows.reduced (10, 8);
    c.removeFromLeft (52);
    const int cw = c.getWidth() / kSteps;
    c.removeFromTop (286);
    auto t = c.withX (c.getX() + i * cw).withWidth (cw).withTrimmedBottom (24);
    return t.toFloat().withSizeKeepingCentre (22.0f, 22.0f);
}

juce::Rectangle<float> KuggeEditor::resetJack() const
{
    auto j = jack (0);
    return j.withX ((float) rows.getX() + 18.0f);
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

void KuggeEditor::paint (juce::Graphics& g)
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

    drawPanel (g, left, "KLOCKA", sprak::trU ("SQ-10"));
    drawPanel (g, rows, "SEKVENS", sprak::trU ("3 KANALER × 12 STEG"));
    drawPanel (g, klockaYta, "KLOCKA IN", "");
    drawPanel (g, utYta, "MIDI UT", "");
    drawPanel (g, rostYta, "RÖST", "");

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
        const char* nm[] = { "CH-A", "CH-B", "CH-C", "TRIG" };
        const int ys[] = { 0, 100, 200, 286 };
        const int hs[] = { 100, 100, 86, c.getHeight() - 286 };
        for (int r = 0; r < 4; ++r)
        {
            g.setColour (r == 0 ? sodium : r == 1 ? cold : r == 2 ? concrete : muted);
            g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
            g.drawText (sprak::trU (nm[r]), names.withY (c.getY() + ys[r]).withHeight (r == 3 ? 40 : hs[r]), juce::Justification::centredLeft);
        }
        for (int i = 0; i < kSteps; ++i)
        {
            const float x = (float) (c.getX() + i * cw) + cw * 0.5f;
            g.setColour (muted);
            g.setFont (juce::FontOptions (9.5f));
            g.drawText (juce::String (i + 1), juce::Rectangle<float> (x - 12.0f, (float) c.getY() - 1.0f, 24.0f, 10.0f), juce::Justification::centred);
            const bool litA = pos >= 0 && (ser ? pos == i : pos % kSteps == i);
            const bool litB = pos >= 0 && (ser ? pos == i + kSteps : pos % kSteps == i);
            auto ledA = juce::Rectangle<float> (x + 10.0f, (float) c.getY() + 1.0f, 7.0f, 7.0f);
            auto ledB = ledA.withY ((float) c.getY() + 101.0f);
            g.setColour (litA ? sodium : juce::Colour (0xff3a2a1c)); g.fillEllipse (ledA);
            g.setColour (litB ? cold : juce::Colour (0xff1c3236)); g.fillEllipse (ledB);
        }
    }

    // TRIG OUT-jack och RESET IN
    const int reset = (int) proc.apvts.getRawParameterValue ("reset")->load();
    for (int i = 0; i < kSteps; ++i) drawJack (g, jack (i), reset == i + 1);
    drawJack (g, resetJack(), reset > 0);
    g.setColour (muted);
    g.setFont (juce::FontOptions (9.0f, juce::Font::bold));
    g.drawText (sprak::trU ("RESET IN"), resetJack().translated (0, 14.0f).withSizeKeepingCentre (60.0f, 12.0f), juce::Justification::centred);
}

void KuggeEditor::paintOverChildren (juce::Graphics& g)
{
    // patchkabeln: TRIG OUT från steget till RESET IN, hänger lite som en riktig kabel
    const int reset = (int) proc.apvts.getRawParameterValue ("reset")->load();
    if (reset < 1 || about.isVisible() || ruta.isVisible()) return;
    const auto a = jack (reset - 1).getCentre(), b = resetJack().getCentre();
    const float sag = 26.0f + std::abs (a.x - b.x) * 0.08f;
    juce::Path cable;
    cable.startNewSubPath (a);
    cable.cubicTo (a.x, a.y + sag, b.x, b.y + sag, b.x, b.y);
    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.strokePath (cable, juce::PathStrokeType (5.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded), juce::AffineTransform::translation (0, 3.0f));
    g.setColour (sodium);
    g.strokePath (cable, juce::PathStrokeType (3.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    for (auto pt : { a, b })
    {
        g.setColour (sodiumDk);
        g.fillEllipse (juce::Rectangle<float> (12.0f, 12.0f).withCentre (pt));
        g.setColour (juce::Colour (0xff111213));
        g.fillEllipse (juce::Rectangle<float> (5.0f, 5.0f).withCentre (pt));
    }
}

// ---------------------------------------------------------------- mus
void KuggeEditor::mouseDown (const juce::MouseEvent& e)
{
    const auto p = e.position;
    if (logoYta.contains (e.getPosition())) { about.setVisible (true); about.toFront (false); return; }
    auto* prm = proc.apvts.getParameter ("reset");
    if (prm == nullptr) return;
    const int reset = (int) proc.apvts.getRawParameterValue ("reset")->load();
    auto satt = [prm] (int v) { prm->beginChangeGesture(); prm->setValueNotifyingHost (prm->convertTo0to1 ((float) v)); prm->endChangeGesture(); };

    if (resetJack().expanded (6.0f).contains (p)) { satt (0); repaint(); return; }
    for (int i = 0; i < kSteps; ++i)
        if (jack (i).expanded (6.0f).contains (p))
        {
            satt (reset == i + 1 ? 0 : i + 1);   // klick = koppla kabeln hit, klick igen = dra ur den
            repaint();
            return;
        }
}

void KuggeEditor::timerCallback()
{
    const int pos = proc.livePos.load();
    const bool run = proc.liveRunning.load();
    if (pos != lastPos || run != lastRun || proc.liveGate.load()) { lastPos = pos; lastRun = run; repaint (left); repaint (rows); }
    startStop.setToggleState (run, juce::dontSendNotification);
}
