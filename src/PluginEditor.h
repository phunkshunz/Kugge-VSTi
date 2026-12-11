#pragma once

#include "PluginProcessor.h"
#include "Gui.h"
#include "Sprak.h"
#include "Licens.h"
#include "About.h"

// Panelen ritas alltid i 1290 × 716 och skalas av KuggeEditor (fönstret går att dra större och mindre).
class KuggePanel : public juce::Component, private juce::Timer
{
public:
    explicit KuggePanel (KuggeProcessor&);
    ~KuggePanel() override;
    static constexpr int kTidH = 64, kRaderH = 362 + kTidH;   // TID-raden under SLÄP
    static constexpr int kW = 1290, kH = 716 + kTidH;

    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    void timerCallback() override;
    void texter();
    juce::Rectangle<float> jack (int i) const;     // TRIG OUT-jacket för steg i
    juce::Rectangle<float> resetJack() const { return inJack (0); }
    juce::Rectangle<float> inJack (int k) const;   // 0 RESET IN, 1 STEP IN, 2 START/STOP IN
    void satt (const juce::String& id, int v);

    using BtnAtt = juce::AudioProcessorValueTreeState::ButtonAttachment;
    using BoxAtt = juce::AudioProcessorValueTreeState::ComboBoxAttachment;

    KuggeProcessor& proc;
    ArmLnF lnf;

    std::array<Knob, kugge::kSteps> kA, kB, kC, kD, kT;   // kD = SLÄP, kT = TID
    std::array<juce::TextButton, kugge::kSteps> trigBtn, stegBtn;   // stegBtn: steg på/av
    std::array<std::unique_ptr<BtnAtt>, kugge::kSteps> stegAtt;
    juce::TextButton slapBtn, tidBtn, lasBtn, hemBtn;
    std::unique_ptr<BtnAtt> slapAtt, tidAtt, lasAtt;
    std::array<std::unique_ptr<BtnAtt>, kugge::kSteps> trigAtt;

    Knob speed, mode, portA, portB, duty, lin, x2, d2, grund, kanal, trigNot, trigKanal;
    Knob kall, kryp;
    juce::ComboBox presetBox;
    juce::TextButton prevBtn { "<" }, nextBtn { ">" }, diceA { "A" }, diceB { "B" }, diceC { "C" }, diceSlap, diceTid, diceAll;
    void visaPreset();
    Knob vaxB, langB, vaxC, langC;
    std::array<Knob, 4> ccKnob;
    juce::TextButton startStop { "START / STOP" }, stepBtn { "STEP" };
    juce::TextButton synk, range, vard, midiSteg, navBtn;   // texterna sätts i konstruktorn (UTF-8)
    std::unique_ptr<BtnAtt> synkAtt, rangeAtt, vardAtt, midiStegAtt, navAtt;
    juce::ComboBox ctill;
    std::unique_ptr<BoxAtt> ctillAtt;
    std::array<juce::ComboBox, 4> dest;
    std::array<std::unique_ptr<BoxAtt>, 4> destAtt;
    sprak::Knapp spraket;

    juce::Rectangle<int> header, left, rows, bottom, klockaYta, utYta, presetYta, slumpYta, logoYta;
    int lastPos = -2;
    bool lastRun = false;

    AboutOverlay about { "KUGGE", "SQ-10 STYLE ANALOG SEQUENCER" };
    licens::Ruta ruta;
    juce::TooltipWindow tips { this, 600 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (KuggePanel)
};

class KuggeEditor : public juce::AudioProcessorEditor
{
public:
    explicit KuggeEditor (KuggeProcessor& p) : AudioProcessorEditor (&p), proc (p), panel (p)
    {
        addAndMakeVisible (panel);
        setResizable (true, true);
        if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) KuggePanel::kW / (double) KuggePanel::kH);
        setResizeLimits (KuggePanel::kW / 2, KuggePanel::kH / 2, KuggePanel::kW * 3 / 2, KuggePanel::kH * 3 / 2);
        const float sk = juce::jlimit (0.5f, 1.5f, proc.skala());
        setSize (juce::roundToInt (KuggePanel::kW * sk), juce::roundToInt (KuggePanel::kH * sk));
        klar = true;
    }
    void resized() override
    {
        const float sk = (float) getWidth() / (float) KuggePanel::kW;
        panel.setBounds (0, 0, KuggePanel::kW, KuggePanel::kH);
        panel.setTransform (juce::AffineTransform::scale (sk));
        if (klar && getWidth() > 0) proc.sattSkala (sk);   // spara storleken först när fönstret finns
    }
private:
    KuggeProcessor& proc;
    KuggePanel panel;
    bool klar = false;
};
