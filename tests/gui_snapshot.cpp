// Ritar KUGGE-panelen till PNG: KuggeSnapshot ut.png
// Rattarna får ett musikaliskt mönster och några kablar kopplas, så att bilden visar maskinen i arbete.
#include "../src/PluginEditor.h"
#include "../src/PluginProcessor.h"
using namespace juce;

int main (int argc, char** argv)
{
    ScopedJuceInitialiser_GUI init;
    KuggeProcessor p;
    licens::upplast().store (true);   // bara för bilden
    p.setRateAndBufferSizeDetails (48000, 512); p.prepareToPlay (48000, 512);

    auto set = [&p] (const String& id, float v) { if (auto* prm = p.apvts.getParameter (id)) prm->setValueNotifyingHost (prm->convertTo0to1 (v)); };
    const float a[] = { 0.5f, 0.5f, 0.75f, 0.5f, 0.42f, 0.5f, 0.92f, 0.5f, 0.5f, 0.58f, 0.33f, 0.5f };
    const float b[] = { 0.3f, 0.45f, 0.6f, 0.7f, 0.55f, 0.4f, 0.8f, 0.65f, 0.35f, 0.5f, 0.72f, 0.2f };
    const float c[] = { 1.0f, 0.4f, 0.7f, 0.4f, 0.9f, 0.4f, 0.7f, 0.5f, 1.0f, 0.3f, 0.6f, 0.45f };
    const float sl[] = { 0, 0.2f, 0, 0.5f, 0, 0.15f, 0, 0.6f, 0, 0.2f, 0, 0.35f };
    for (int i = 0; i < 12; ++i)
    {
        set ("a" + String (i + 1), a[i]); set ("b" + String (i + 1), b[i]); set ("c" + String (i + 1), c[i]); set ("slap" + String (i + 1), sl[i]);
    }
    set ("reset", 9); set ("k4", 1); set ("vaxelB", 2); set ("langdB", 5);
    set ("t1", 1); set ("t5", 1); set ("t7", 1);
    set ("portA", 0.25f); set ("on6", 0); set ("slapPa", 1); set ("duty", 0.6f); set ("kall", 0.4f);
    const float td[] = { 0.5f, 0.5f, 0.85f, 0.25f, 0.5f, 0.5f, 0.7f, 0.3f, 0.5f, 0.5f, 0.5f, 0.6f };
    for (int i = 0; i < 12; ++i) set ("tid" + String (i + 1), td[i]);
    set ("tidPa", 1); set ("kryp", 0.35f);
    p.livePos.store (2); p.livePosB.store (4); p.livePosC.store (2); p.liveRunning.store (true); p.liveGate.store (true);

    std::unique_ptr<AudioProcessorEditor> ed (p.createEditor());
    ed->resized();
    auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
    File f (File::getCurrentWorkingDirectory().getChildFile (argc > 1 ? argv[1] : "kugge.png"));
    f.deleteFile(); FileOutputStream out (f); PNGImageFormat().writeImageToStream (img, out);
    std::printf ("skrev %s (%dx%d)\n", f.getFullPathName().toRawUTF8(), ed->getWidth(), ed->getHeight());
}
