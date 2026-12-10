//==============================================================================
/** Renders the REAL NuReel editor (instantiated from the built plugin code,
    exactly as a user sees it) to PNGs for the face-asset pass check.
    These are screenshots of the built editor, NOT the design mockup art.
    Headless snapshot — no window is opened.
      (a) default--stopped.png  — defaults, host stopped: STOP lit, reels at
          rest, HISS knob present and labelled in the strip.
      (b) playing--reels-turned.png — transport forced to "playing" via the
          processor's test override: PLAY lit and the reel angle has
          advanced (printed), so the snapshot shows the reels mid-turn.
    Usage: NuReelShot <outDir> */
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"
#include <cstdio>

static void pumpLoop (int ms)
{
    if (auto* mm = juce::MessageManager::getInstance())
    {
        struct Stopper : juce::Timer
        {
            void timerCallback() override
            {
                stopTimer();
                if (auto* m = juce::MessageManager::getInstance()) m->stopDispatchLoop();
            }
        };
        Stopper stopper;
        stopper.startTimer (ms);
        mm->runDispatchLoop();
    }
}

// Snapshot one already-created editor.
static bool snap (juce::AudioProcessorEditor& ed, const juce::File& file)
{
    auto img = ed.createComponentSnapshot (ed.getLocalBounds(), false, 1.0f);
    file.deleteFile();
    juce::FileOutputStream stream (file);
    if (! stream.openedOk()) return false;
    juce::PNGImageFormat png;
    return png.writeImageToStream (img, stream);
}

int main (int argc, char* argv[])
{
    juce::ScopedJuceInitialiser_GUI init;
    if (argc < 2) { std::printf ("usage: NuReelShot <outDir>\n"); return 2; }
    juce::File dir (juce::String (argv[1]).unquoted());
    dir.createDirectory();

    // Two processors + two editors alive at once, ONE message-loop pump:
    // runDispatchLoop cannot be restarted after stopDispatchLoop in this
    // JUCE build, so sequential per-shot pumps starve the second editor's
    // timer. Both editors settle/animate during the single pump below.
    NuReelProcessor procStopped, procPlaying;
    for (auto* p : { &procStopped, &procPlaying })
    {
        p->setPlayConfigDetails (2, 2, 48000.0, 512);
        p->prepareToPlay (48000.0, 512);
    }
    procStopped.setTransportOverride (0); // stopped
    procPlaying.setTransportOverride (1); // playing
    // Run 2 s of silent blocks through the playing processor's real
    // processBlock so its transport state + counter advance exactly as
    // they do in a host.
    {
        juce::AudioBuffer<float> buf (2, 512);
        juce::MidiBuffer midi;
        for (int i = 0; i < (int) (2.0 * 48000.0 / 512.0); ++i)
        {
            buf.clear(); // fresh silence every block, as a host would feed
            procPlaying.processBlock (buf, midi);
        }
    }

    std::unique_ptr<juce::AudioProcessorEditor> edStopped (procStopped.createEditor());
    std::unique_ptr<juce::AudioProcessorEditor> edPlaying (procPlaying.createEditor());
    if (edStopped == nullptr || edPlaying == nullptr) { std::printf ("editor creation FAILED\n"); return 1; }
    edStopped->setSize (1024, 660);
    edPlaying->setSize (1024, 660);

    pumpLoop (1300); // both editors' attachments settle; the playing one's reels turn
    std::printf ("    [debug] peaks stopped %.5f/%.5f, playing %.5f/%.5f\n",
                 procStopped.getPeak (0), procStopped.getPeak (1),
                 procPlaying.getPeak (0), procPlaying.getPeak (1));

    const float angleStopped = static_cast<NuReelEditor*> (edStopped.get())->getReelAngleForTest();
    const float anglePlaying = static_cast<NuReelEditor*> (edPlaying.get())->getReelAngleForTest();
    bool okA = snap (*edStopped, dir.getChildFile ("default--stopped.png"));
    bool okB = snap (*edPlaying, dir.getChildFile ("playing--reels-turned.png"));
    std::printf ("shot default--stopped.png     %s  (reel angle %.3f rad, timer ticks %d)\n",
                 okA ? "OK" : "FAILED", angleStopped,
                 static_cast<NuReelEditor*> (edStopped.get())->getTimerCallCountForTest());
    std::printf ("shot playing--reels-turned.png %s  (reel angle %.3f rad, timer ticks %d)\n",
                 okB ? "OK" : "FAILED", anglePlaying,
                 static_cast<NuReelEditor*> (edPlaying.get())->getTimerCallCountForTest());

    bool turned = anglePlaying > angleStopped + 0.5f;
    std::printf ("reels %s while playing (advanced %.3f rad vs the stopped shot)\n",
                 turned ? "TURN" : "DID NOT TURN", anglePlaying - angleStopped);
    return (okA && okB && turned) ? 0 : 1;
}
