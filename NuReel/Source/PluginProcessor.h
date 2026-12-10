#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "TapeEngine.h"

//==============================================================================
/**
    NuReel v1.0.0 — 2-inch reel-to-reel tape character for vocals.
    "NuReel by Nu Legacy", NuWorld Inc.

    Tape saturation is the point: DRIVE fattens/thickens the vocal
    (harmonic saturation + low-end head bump + gentle soft-clip glue).
    HISS is a real rotary-knob parameter (Sonny's acceptance condition,
    Dec 9 2026). The transport row is a STATE DISPLAY following the host
    transport via AudioPlayHead — it never drives the DAW.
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

    // Transport state display (host-reported via AudioPlayHead; in the
    // standalone, "playing" = the audio device is running blocks through us).
    bool isTransportPlaying() const
    {
        const int o = transportOverride.load();
        return o >= 0 ? (o == 1) : transportPlaying.load();
    }
    bool isTransportRecording() const { return transportRecording.load(); }
    double getTransportSeconds() const { return transportSeconds.load(); }

    // Test hook for the editor-snapshot harness: -1 = follow real state,
    // 0 = forced stopped, 1 = forced playing.
    void setTransportOverride (int v) { transportOverride.store (v); }
    int getTransportOverride() const { return transportOverride.load(); }

private:
    void refreshEngineSettings (bool force);
    void updateTransportState (int numSamples);

    TapeEngine engine;
    double currentSampleRate = 48000.0;
    TapeEngine::Settings lastSettings;
    bool haveLastSettings = false;
    std::array<std::atomic<float>, 2> peakLevels { 0.0f, 0.0f };
    std::atomic<bool> transportPlaying { false };
    std::atomic<bool> transportRecording { false };
    std::atomic<double> transportSeconds { 0.0 };
    std::atomic<int> transportOverride { -1 };
    double accumulatedSeconds = 0.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (NuReelProcessor)
};
