#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "TapeEngine.h"

//==============================================================================
/**
    NuReel v1.0.1 — 2-inch reel-to-reel tape character for vocals.
    "NuReel by Nu Legacy", NuWorld Inc.

    Tape saturation is the point: DRIVE fattens/thickens the vocal
    (harmonic saturation + low-end head bump + gentle soft-clip glue).
    HISS is a real rotary-knob parameter (Sonny's acceptance condition,
    Dec 9 2026). In a host, the transport row is a STATE DISPLAY following
    the host transport via AudioPlayHead — it never drives the DAW.
    In the standalone there is no host transport, so PLAY/STOP are real
    controls driving an internal transport flag instead (v1.0.1 fix:
    previously the standalone's PLAY could never engage, so the reels
    never turned outside a DAW).
*/
class NuReelProcessor : public juce::AudioProcessor
{
public:
    NuReelProcessor();
    ~NuReelProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;

    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "NuReel"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.5; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    juce::AudioProcessorValueTreeState parameters;

    std::atomic<float>* driveParam     = nullptr;
    std::atomic<float>* toneParam      = nullptr;
    std::atomic<float>* wowParam       = nullptr;
    std::atomic<float>* hissParam      = nullptr;
    std::atomic<float>* outputParam    = nullptr;
    std::atomic<float>* speedParam     = nullptr;
    std::atomic<float>* characterParam = nullptr;
    std::atomic<float>* textureParam   = nullptr;
    std::atomic<float>* bypassParam    = nullptr;

    float getPeak (int ch) const { return peakLevels[(size_t) juce::jlimit (0, 1, ch)].load(); }
    bool isBypassed() const { return bypassParam != nullptr && *bypassParam > 0.5f; }

    // Transport state. In a host this is host-reported via AudioPlayHead.
    // In the standalone there is no host, so it follows the internal
    // transport flag the editor's PLAY/STOP buttons drive.
    bool isTransportPlaying() const
    {
        const int o = transportOverride.load();
        if (o >= 0) return o == 1;
        if (isStandalone()) return standalonePlaying.load();
        return transportPlaying.load();
    }
    bool isTransportRecording() const { return transportRecording.load(); }
    double getTransportSeconds() const { return transportSeconds.load(); }

    // True when running as the standalone app (no host transport exists),
    // or when the bench forces standalone mode via setStandaloneForTest().
    bool isStandalone() const
    {
        return wrapperType == wrapperType_Standalone || standaloneForTest.load();
    }

    // Standalone internal transport: the editor's PLAY/STOP buttons call
    // this. No effect on the audio path — the tape engine processes audio
    // exactly as it does in a stopped host; this flag only drives the
    // transport display, the counter and the reel animation.
    void setStandalonePlaying (bool b) { standalonePlaying.store (b); }
    bool getStandalonePlaying() const { return standalonePlaying.load(); }

    // Test hook for the editor-snapshot harness: -1 = follow real state,
    // 0 = forced stopped, 1 = forced playing.
    void setTransportOverride (int v) { transportOverride.store (v); }
    int getTransportOverride() const { return transportOverride.load(); }

    // Test hook: make this instance behave as the standalone wrapper so
    // the bench can exercise the internal transport headless.
    void setStandaloneForTest (bool b) { standaloneForTest.store (b); }

private:
    void refreshEngineSettings (bool force);
    void updateTransportState (int numSamples);

    TapeEngine engine;
    double currentSampleRate = 48000.0;
    TapeEngine::Settings lastSettings;
    bool haveLastSettings = false;
    std::array<std::atomic<float>, 2> peakLevels { 0.0f, 0.0f };
    std::atomic<bool> transportPlaying { false };
    std::atomic<bool> standalonePlaying { false };
    std::atomic<bool> standaloneForTest { false };
    std::atomic<bool> transportRecording { false };
    std::atomic<double> transportSeconds { 0.0 };
    std::atomic<int> transportOverride { -1 };
    double accumulatedSeconds = 0.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (NuReelProcessor)
};
