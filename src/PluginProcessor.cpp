#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Licens.h"

using namespace kugge;
using APF = juce::AudioParameterFloat;
using APB = juce::AudioParameterBool;
using APC = juce::AudioParameterChoice;
using API = juce::AudioParameterInt;

static juce::String sid (const char* p, int i) { return juce::String (p) + juce::String (i + 1); }

juce::AudioProcessorValueTreeState::ParameterLayout KuggeProcessor::layout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    auto pct = [] (float v, int) { return juce::String (juce::roundToInt (v * 100.0f)); };

    // 3 kanaler × 12 steg (manualens 18)
    for (int i = 0; i < kSteps; ++i)
    {
        l.add (std::make_unique<APF> (juce::ParameterID { sid ("a", i), 1 }, "A " + juce::String (i + 1), juce::NormalisableRange<float> (0, 1), 0.5f));
        l.add (std::make_unique<APF> (juce::ParameterID { sid ("b", i), 1 }, "B " + juce::String (i + 1), juce::NormalisableRange<float> (0, 1), 0.5f));
        l.add (std::make_unique<APF> (juce::ParameterID { sid ("c", i), 1 }, "C " + juce::String (i + 1), juce::NormalisableRange<float> (0, 1), 0.7f));
        l.add (std::make_unique<APB> (juce::ParameterID { sid ("t", i), 1 }, "TRIG " + juce::String (i + 1), false));
        l.add (std::make_unique<APF> (juce::ParameterID { sid ("slap", i), 1 }, "SLAP " + juce::String (i + 1), juce::NormalisableRange<float> (0, 1), 0.0f, juce::AudioParameterFloatAttributes().withStringFromValueFunction (pct)));
        l.add (std::make_unique<APC> (juce::ParameterID { sid ("k", i), 1 }, "KABEL " + juce::String (i + 1), juce::StringArray { "-", "STEP IN", "START/STOP IN" }, 0));
    }

    l.add (std::make_unique<APC> (juce::ParameterID { "mode", 1 }, "MODE",
                                  juce::StringArray { "a 3x12 STEGAT", "b 3x12 KONTINUERLIGT", "c 3x12 EN GANG",
                                                      "d 1x24 STEGAT", "e 1x24 KONTINUERLIGT", "f 1x24 EN GANG" }, 1));
    juce::StringArray rs { "-" };
    for (int i = 1; i <= kSteps; ++i) rs.add (juce::String (i));
    l.add (std::make_unique<APC> (juce::ParameterID { "reset", 1 }, "RESET", rs, 0));

    l.add (std::make_unique<APF> (juce::ParameterID { "speed", 1 }, "SPEED", juce::NormalisableRange<float> (0, 1), 0.7f));
    l.add (std::make_unique<APB> (juce::ParameterID { "synk", 1 }, "SYNK", true));
    l.add (std::make_unique<APF> (juce::ParameterID { "lin", 1 }, "LINEAR IN", juce::NormalisableRange<float> (0, 5), 0.0f));
    l.add (std::make_unique<APF> (juce::ParameterID { "x2", 1 }, "x2-VOLT", juce::NormalisableRange<float> (0, 5), 0.0f));
    l.add (std::make_unique<APF> (juce::ParameterID { "d2", 1 }, "/2-VOLT", juce::NormalisableRange<float> (0, 5), 0.0f));
    l.add (std::make_unique<APC> (juce::ParameterID { "ctill", 1 }, "C OUT TILL", juce::StringArray { "-", "LIN IN", "x2-VOLT", "/2-VOLT" }, 0));
    l.add (std::make_unique<APF> (juce::ParameterID { "duty", 1 }, "DUTY", juce::NormalisableRange<float> (0, 1), 0.5f, juce::AudioParameterFloatAttributes().withStringFromValueFunction (pct)));
    l.add (std::make_unique<APF> (juce::ParameterID { "portA", 1 }, "PORT-A", juce::NormalisableRange<float> (0, 1), 0.0f, juce::AudioParameterFloatAttributes().withStringFromValueFunction (pct)));
    l.add (std::make_unique<APF> (juce::ParameterID { "portB", 1 }, "PORT-B", juce::NormalisableRange<float> (0, 1), 0.0f, juce::AudioParameterFloatAttributes().withStringFromValueFunction (pct)));
    l.add (std::make_unique<APB> (juce::ParameterID { "range5", 1 }, "RANGE 5V", false));
    l.add (std::make_unique<APB> (juce::ParameterID { "vard", 1 }, "FOLJ DAW", true));
    l.add (std::make_unique<APB> (juce::ParameterID { "midisteg", 1 }, "MIDI STEG", false));

    // MASKINHALLEN-EXTRA
    juce::StringArray vx; for (int i = 0; i < kVaxelN; ++i) vx.add (juce::String::fromUTF8 (kVaxelNamn[i]));
    l.add (std::make_unique<APC> (juce::ParameterID { "vaxelB", 1 }, "VAXEL B", vx, 0));
    l.add (std::make_unique<APC> (juce::ParameterID { "vaxelC", 1 }, "VAXEL C", vx, 0));
    l.add (std::make_unique<API> (juce::ParameterID { "langdB", 1 }, "LANGD B", 1, kSteps, kSteps));
    l.add (std::make_unique<API> (juce::ParameterID { "langdC", 1 }, "LANGD C", 1, kSteps, kSteps));
    // NAV: följ låtmotorn i KOLV/BETONG/STÄLLVERKET. Tyst i intro och break, filtret lyfter mot droppet.
    l.add (std::make_unique<APB> (juce::ParameterID { "nav", 1 }, "NAV", false));
    l.add (std::make_unique<APF> (juce::ParameterID { "kall", 1 }, "KALLSTART", juce::NormalisableRange<float> (0, 1), 0.0f, juce::AudioParameterFloatAttributes().withStringFromValueFunction (pct)));

    // MIDI ut
    const juce::StringArray dest { "Av", "Ton", "CC", "Pitchbend", "Velocity" };
    const char* chn[] = { "A", "B", "C", "AB" };
    const int defDest[] = { MalTon, MalCC, MalVelocity, MalAv };
    const int defCC[] = { 1, 74, 71, 16 };
    for (int k = 0; k < 4; ++k)
    {
        l.add (std::make_unique<APC> (juce::ParameterID { juce::String ("dest") + chn[k], 1 }, juce::String (chn[k]) + " UT", dest, defDest[k]));
        l.add (std::make_unique<API> (juce::ParameterID { juce::String ("cc") + chn[k], 1 }, juce::String (chn[k]) + " CC", 0, 127, defCC[k]));
    }
    l.add (std::make_unique<API> (juce::ParameterID { "grund", 1 }, "GRUNDTON", 24, 96, 48));
    l.add (std::make_unique<API> (juce::ParameterID { "kanal", 1 }, "MIDI-KANAL", 1, 16, 1));
    l.add (std::make_unique<API> (juce::ParameterID { "trignot", 1 }, "TRIG-TON", 0, 115, 36));
    l.add (std::make_unique<API> (juce::ParameterID { "trigkanal", 1 }, "TRIG-KANAL", 1, 16, 10));

    // inbyggd röst
    l.add (std::make_unique<APB> (juce::ParameterID { "rost", 1 }, "ROST", true));
    l.add (std::make_unique<APF> (juce::ParameterID { "vag", 1 }, "VAG", juce::NormalisableRange<float> (0, 1), 0.0f, juce::AudioParameterFloatAttributes().withStringFromValueFunction (pct)));
    l.add (std::make_unique<APF> (juce::ParameterID { "cut", 1 }, "CUTOFF", juce::NormalisableRange<float> (0, 1), 0.45f, juce::AudioParameterFloatAttributes().withStringFromValueFunction (pct)));
    l.add (std::make_unique<APF> (juce::ParameterID { "reso", 1 }, "PEAK", juce::NormalisableRange<float> (0, 1), 0.35f, juce::AudioParameterFloatAttributes().withStringFromValueFunction (pct)));
    l.add (std::make_unique<APF> (juce::ParameterID { "bcut", 1 }, "B TILL FILTER", juce::NormalisableRange<float> (0, 1), 0.5f, juce::AudioParameterFloatAttributes().withStringFromValueFunction (pct)));
    l.add (std::make_unique<APF> (juce::ParameterID { "cvol", 1 }, "C TILL VCA", juce::NormalisableRange<float> (0, 1), 0.5f, juce::AudioParameterFloatAttributes().withStringFromValueFunction (pct)));
    l.add (std::make_unique<APF> (juce::ParameterID { "vol", 1 }, "VOLYM", juce::NormalisableRange<float> (0, 1), 0.7f, juce::AudioParameterFloatAttributes().withStringFromValueFunction (pct)));
    return l;
}

KuggeProcessor::KuggeProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "KUGGE", layout())
{
    auto get = [this] (const juce::String& id) { return apvts.getRawParameterValue (id); };
    for (int i = 0; i < kSteps; ++i) { pA[(size_t) i] = get (sid ("a", i)); pB[(size_t) i] = get (sid ("b", i)); pC[(size_t) i] = get (sid ("c", i)); pTrig[(size_t) i] = get (sid ("t", i)); pSlap[(size_t) i] = get (sid ("slap", i)); pKabel[(size_t) i] = get (sid ("k", i)); }
    pVaxelB = get ("vaxelB"); pVaxelC = get ("vaxelC"); pLangdB = get ("langdB"); pLangdC = get ("langdC"); pKall = get ("kall"); pNav = get ("nav");
    pMode = get ("mode"); pReset = get ("reset"); pSpeed = get ("speed"); pSynk = get ("synk");
    pLin = get ("lin"); pX2 = get ("x2"); pD2 = get ("d2"); pCTill = get ("ctill"); pDuty = get ("duty");
    pPortA = get ("portA"); pPortB = get ("portB"); pRange = get ("range5"); pVard = get ("vard"); pMidiSteg = get ("midisteg");
    pGrund = get ("grund"); pKanal = get ("kanal"); pTrigNot = get ("trignot"); pTrigKanal = get ("trigkanal");
    pRostPa = get ("rost"); pVag = get ("vag"); pCut = get ("cut"); pReso = get ("reso"); pBCut = get ("bcut"); pCVol = get ("cvol"); pVol = get ("vol");
    const char* chn[] = { "A", "B", "C", "AB" };
    for (int k = 0; k < 4; ++k) { pDest[(size_t) k] = get (juce::String ("dest") + chn[k]); pCC[(size_t) k] = get (juce::String ("cc") + chn[k]); }
    licens::kontrollera();
}

bool KuggeProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo() || l.getMainOutputChannelSet() == juce::AudioChannelSet::mono();
}

void KuggeProcessor::prepareToPlay (double sampleRate, int)
{
    sr = sampleRate;
    motor.prepare (sr);
    rost.prepare (sr);
    nav.open();
    noteOn = -1; trigOn = -1; lastCC.fill (-1); lastBend = -100000; portSent = false;
}

void KuggeProcessor::readPanel()
{
    for (int i = 0; i < kSteps; ++i)
    {
        panel.a[(size_t) i] = pA[(size_t) i]->load(); panel.b[(size_t) i] = pB[(size_t) i]->load(); panel.c[(size_t) i] = pC[(size_t) i]->load();
        panel.slap[(size_t) i] = pSlap[(size_t) i]->load(); panel.kabel[(size_t) i] = (int) pKabel[(size_t) i]->load();
    }
    panel.vaxelB = (int) pVaxelB->load(); panel.vaxelC = (int) pVaxelC->load();
    panel.langdB = (int) pLangdB->load(); panel.langdC = (int) pLangdC->load();
    panel.kall = pKall->load();
    panel.mode = (int) pMode->load();
    panel.resetStep = (int) pReset->load();
    panel.speed = pSpeed->load();
    panel.synk = pSynk->load() > 0.5f;
    panel.linIn = pLin->load(); panel.x2In = pX2->load(); panel.d2In = pD2->load();
    panel.cTill = (int) pCTill->load();
    panel.duty = pDuty->load();
    panel.portA = pPortA->load(); panel.portB = pPortB->load();
    panel.range5 = pRange->load() > 0.5f;
    rp.vag = pVag->load(); rp.cutoff = pCut->load(); rp.reso = pReso->load(); rp.bCut = pBCut->load(); rp.cVol = pCVol->load(); rp.vol = pVol->load();
}

void KuggeProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals nd;
    const int n = buffer.getNumSamples();
    buffer.clear();
    readPanel();

    // Utan nyckel: tyst och ingen MIDI ut (som de andra maskinerna)
    if (! licens::upplast().load (std::memory_order_relaxed)) { midi.clear(); return; }

    // DAW:ens tempo och transport
    bool playing = false;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm()) panel.bpm = *b;
            playing = pos->getIsPlaying();
        }

    // MIDI in: STEG-ingången (manualens 7) när MIDI STEG är på
    juce::MidiBuffer in;
    in.swapWith (midi);
    const bool midiSteg = pMidiSteg->load() > 0.5f;
    std::array<int, 64> stepAt {}; size_t nStep = 0;
    if (midiSteg) for (const auto m : in) if (m.getMessage().isNoteOn() && nStep < stepAt.size()) stepAt[nStep++] = m.samplePosition;

    // Knapparna och DAW:en
    if (reqStartStop.exchange (false)) motor.startStop (panel);
    if (pVard->load() > 0.5f && playing != hostWasPlaying)
    {
        if (playing) motor.start (panel); else motor.stop (panel);
    }
    hostWasPlaying = playing;
    if (reqStep.exchange (false)) motor.step (panel);

    const int ch = (int) pKanal->load();
    const int trigCh = (int) pTrigKanal->load();
    const int grund = (int) pGrund->load();
    const bool rostPa = pRostPa->load() > 0.5f;
    std::array<int, 4> dest {};
    for (int k = 0; k < 4; ++k) dest[(size_t) k] = (int) pDest[(size_t) k]->load();
    const float range = panel.range5 ? 5.0f : 1.0f;

    // NAV: läs var låten är (bara när NAV är på och en motor skriver)
    bool tyst = false;
    if (pNav->load() > 0.5f && nav.isOpen())
    {
        navM.update (nav, juce::Time::currentTimeMillis(), (double) n / sr);
        tyst = navM.active && (navM.fas == mh::FasIntro || navM.fas == mh::FasBreak);
        rp.cutoff = juce::jlimit (0.0f, 1.0f, rp.cutoff + 0.3f * navM.lift + 0.15f * navM.drop - 0.1f * navM.brk);
    }

    auto voltFor = [&] (int k) -> float {
        switch (k) { case 0: return motor.utA (panel); case 1: return motor.utB (panel); case 2: return motor.voltC(); default: return motor.utA (panel) + motor.utB (panel); }
    };
    auto norm01 = [&] (int k, float v) -> float {   // volt till 0..1 för CC och velocity
        if (k == 2) return juce::jlimit (0.0f, 1.0f, v / 5.0f);
        const float r = k == 3 ? 2.0f * range : range;
        return juce::jlimit (0.0f, 1.0f, (v / r + 1.0f) * 0.5f);
    };

    // PORTAMENTO till en extern synt: CC 5 (tid) och CC 65 (på/av) när A spelar toner
    if (dest[0] == MalTon && std::abs (panel.portA - lastPortA) > 0.005f)
    {
        lastPortA = panel.portA;
        midi.addEvent (juce::MidiMessage::controllerEvent (ch, 5, juce::roundToInt (panel.portA * 127.0f)), 0);
        midi.addEvent (juce::MidiMessage::controllerEvent (ch, 65, panel.portA > 0.005f ? 127 : 0), 0);
    }

    auto* L = buffer.getWritePointer (0);
    auto* R = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : nullptr;
    size_t si = 0;
    bool wasGate = motor.gate();

    for (int s = 0; s < n; ++s)
    {
        while (si < nStep && stepAt[si] <= s) { motor.step (panel); ++si; }
        const bool adv = motor.tick (panel);
        const int pos = motor.position();

        if (adv)
        {
            // ny ton: ta bort den gamla först
            if (noteOn >= 0) { midi.addEvent (juce::MidiMessage::noteOff (noteCh, noteOn), s); noteOn = -1; }
            auto stegV = [&] (int k) { return k == 0 ? motor.stegA (panel, pos) : k == 1 ? motor.stegB (panel, pos) : k == 2 ? motor.stegC (panel, pos) : motor.stegA (panel, pos) + motor.stegB (panel, pos); };
            int vel = 100;
            for (int k = 0; k < 4; ++k) if (dest[(size_t) k] == MalVelocity) vel = juce::jlimit (1, 127, juce::roundToInt (norm01 (k, stegV (k)) * 126.0f) + 1);
            for (int k = 0; k < 4 && ! tyst; ++k)
                if (dest[(size_t) k] == MalTon)
                {
                    const float v = stegV (k);
                    noteOn = juce::jlimit (0, 127, grund + juce::roundToInt (v * 12.0f));   // 1 V per oktav
                    noteCh = ch;
                    midi.addEvent (juce::MidiMessage::noteOn (ch, noteOn, (juce::uint8) vel), s);
                    break;
                }
            // TRIG OUT för steget, som en egen ton (t.ex. till en trummaskin)
            const int jack = pos % kSteps;
            if (trigOn >= 0) { midi.addEvent (juce::MidiMessage::noteOff (trigCh, trigOn), s); trigOn = -1; }
            if (pTrig[(size_t) jack]->load() > 0.5f && ! tyst)
            {
                trigOn = juce::jlimit (0, 127, (int) pTrigNot->load() + jack);
                midi.addEvent (juce::MidiMessage::noteOn (trigCh, trigOn, (juce::uint8) 110), s);
                trigLeft = (int64_t) (0.03 * sr);
            }
        }

        // gaten föll (DUTY): släpp tonen
        const bool g = motor.gate();
        if (wasGate && ! g && noteOn >= 0) { midi.addEvent (juce::MidiMessage::noteOff (noteCh, noteOn), s); noteOn = -1; }
        wasGate = g;
        if (trigOn >= 0 && --trigLeft <= 0) { midi.addEvent (juce::MidiMessage::noteOff (trigCh, trigOn), s); trigOn = -1; }

        // CC och pitchbend: följer spänningen (med portamento), skickas högst var 64:e sampel och bara när de ändras
        if (++ccTimer >= 64 || adv)
        {
            ccTimer = 0;
            for (int k = 0; k < 4; ++k)
            {
                if (dest[(size_t) k] == MalCC)
                {
                    const int v = juce::roundToInt (norm01 (k, voltFor (k)) * 127.0f);
                    if (v != lastCC[(size_t) k]) { lastCC[(size_t) k] = v; midi.addEvent (juce::MidiMessage::controllerEvent (ch, (int) pCC[(size_t) k]->load(), v), s); }
                }
                else if (dest[(size_t) k] == MalBend)
                {
                    const int v = juce::jlimit (0, 16383, juce::roundToInt (norm01 (k, voltFor (k)) * 16383.0f));
                    if (std::abs (v - lastBend) > 8) { lastBend = v; midi.addEvent (juce::MidiMessage::pitchWheel (ch, v), s); }
                }
            }
        }

        // inbyggd röst: A till tonhöjd (glider med PORT-A), B till filtret, C till volymen
        if (rostPa)
        {
            const float smp = rost.render (rp, (double) grund + (double) motor.utA (panel) * 12.0, motor.utB (panel), motor.voltC(), g && ! tyst);
            L[s] = smp; if (R) R[s] = smp;
        }
    }

    // Stoppad: släpp allt som ligger
    if (! motor.isRunning() && ! motor.gate())
    {
        if (noteOn >= 0) { midi.addEvent (juce::MidiMessage::noteOff (noteCh, noteOn), n - 1); noteOn = -1; }
    }

    livePos.store (motor.isRunning() || bas (panel.mode) == 0 || motor.gate() ? motor.position() : -1);
    liveRunning.store (motor.isRunning());
    liveGate.store (motor.gate());
    livePosB.store (motor.posRadB (panel));
    livePosC.store (motor.posRadC (panel));
}

void KuggeProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    if (auto xml = apvts.copyState().createXml()) copyXmlToBinary (*xml, dest);
}

void KuggeProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType())) apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessorEditor* KuggeProcessor::createEditor() { return new KuggeEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new KuggeProcessor(); }
