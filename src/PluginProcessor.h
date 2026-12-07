#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <atomic>
#include "Motor.h"
#include "Rost.h"
#include "Nav.h"

// Vart en kanal (A, B, C, A+B) skickas som MIDI.
enum Mal { MalAv = 0, MalTon, MalCC, MalBend, MalVelocity };

class KuggeProcessor : public juce::AudioProcessor
{
public:
    KuggeProcessor();
    ~KuggeProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "KUGGE"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;

    // Knapparna på panelen. GUI:t sätter, ljudtråden tar.
    std::atomic<bool> reqStartStop { false }, reqStep { false };

    // Läses av GUI:t för lamporna.
    std::atomic<int>  livePos { -1 };     // -1 = står still (lamporna släckta, som på originalet)
    std::atomic<bool> liveRunning { false }, liveGate { false };
    std::atomic<int>  livePosB { 0 }, livePosC { 0 };     // rad B och C (VÄXEL)

    static constexpr const char* kDestNames = "Av|Ton|CC|Pitchbend|Velocity";

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout layout();
    void readPanel();

    kugge::Motor motor;
    kugge::Rost rost;
    kugge::Panel panel;
    kugge::RostParam rp;

    std::array<std::atomic<float>*, kugge::kSteps> pA {}, pB {}, pC {}, pTrig {}, pSlap {}, pKabel {};
    std::atomic<float>* pNav {};
    mh::Nav nav;
    mh::NavMotor navM;
    std::atomic<float> *pVaxelB {}, *pVaxelC {}, *pLangdB {}, *pLangdC {}, *pKall {};
    std::atomic<float> *pMode {}, *pReset {}, *pSpeed {}, *pSynk {}, *pLin {}, *pX2 {}, *pD2 {}, *pCTill {}, *pDuty {},
                       *pPortA {}, *pPortB {}, *pRange {}, *pVard {}, *pMidiSteg {},
                       *pGrund {}, *pKanal {}, *pTrigNot {}, *pTrigKanal {},
                       *pRostPa {}, *pVag {}, *pCut {}, *pReso {}, *pBCut {}, *pCVol {}, *pVol {};
    std::array<std::atomic<float>*, 4> pDest {}, pCC {};

    double sr = 48000.0;
    bool hostWasPlaying = false;
    int  noteOn = -1, noteCh = 1;          // tonen som ligger just nu
    int  trigOn = -1;
    int64_t trigLeft = 0;
    std::array<int, 4> lastCC { -1, -1, -1, -1 };
    int  lastBend = -100000;
    int  ccTimer = 0;
    bool portSent = false;
    float lastPortA = -1.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (KuggeProcessor)
};
