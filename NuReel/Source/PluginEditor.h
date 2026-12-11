#pragma once

#include "PluginProcessor.h"

//==============================================================================
/** NuReel editor — built on the accepted v4 face art (embedded PNG):
    the art supplies the reels, tape path, head block and header; the
    editor seats REAL black-and-gold controls over the transport row and
    rebuilds the bottom control strip as working controls — DRIVE, TONE,
    WOW/FLUTTER, HISS (a real rotary knob, same size/style as the other
    strip knobs), SPEED, OUTPUT, TAPE CHARACTER and TEXTURE selectors,
    live VU + L/R meters. The reels genuinely rotate while the transport
    plays and halt when it stops: each reel is drawn from layers
    extracted from the v4 art itself (tape pack beneath, flange with its
    cutout windows punched through, static gold hub on top), rotated in
    disc space at physically modelled rates — the supply and take-up packs
    trade tape, so their radii and speeds change in opposite directions.
    In a host the transport row is a state display only — its buttons take
    no mouse clicks and never drive the DAW. In the standalone (no host
    transport exists), PLAY and STOP are real controls driving the
    processor's internal transport; REW/REC/F.FWD stay display-only.
*/
class NuReelEditor : public juce::AudioProcessorEditor,
                     private juce::Timer
{
public:
    explicit NuReelEditor (NuReelProcessor& p);
    ~NuReelEditor() override = default;

    void paint (juce::Graphics& g) override;
    void resized() override;

    float getReelAngleForTest() const { return reelAngleL; }
    bool isStandaloneModeForTest() const { return standaloneMode; }
    int getTimerCallCountForTest() const { return timerCallCount; }
    int timerCallCount = 0;

private:
    void timerCallback() override;
    void setChoiceParam (const juce::String& id, int index);
    void drawReelAssembly (juce::Graphics& g, int reelIndex);
    void drawStripPanel (juce::Graphics& g);
    void drawMeters (juce::Graphics& g);

    NuReelProcessor& processor;

    juce::Image faceArt;
    // Reel layers extracted from the v4 art (per reel: pack / flange / hub).
    juce::Image packImg[2], flangeImg[2], hubImg[2];

    juce::TextButton bypassButton { "BYPASS" };
    juce::TextButton speedButtons[2];
    // Transport row: state display in a host (mouse clicks disabled);
    // in the standalone, PLAY/STOP are live controls (see constructor).
    juce::TextButton transportButtons[5];
    bool standaloneMode = false;
    juce::Label counterLabel;

    juce::ComboBox characterBox, textureBox;
    juce::Label characterLabel { {}, "TAPE CHARACTER" }, textureLabel { {}, "TEXTURE" };
    juce::Slider driveSlider, toneSlider, wowSlider, hissSlider, outputSlider;
    juce::Label driveLabel { {}, "DRIVE" }, toneLabel { {}, "TONE" },
                wowLabel { {}, "WOW / FLUTTER" }, hissLabel { {}, "HISS" },
                outputLabel { {}, "OUTPUT" }, speedLabel { {}, "SPEED" };

    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;
    using ComboAttachment  = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    std::unique_ptr<SliderAttachment> driveAtt, toneAtt, wowAtt, hissAtt, outputAtt;
    std::unique_ptr<ButtonAttachment> bypassAtt;
    std::unique_ptr<ComboAttachment> characterAtt, textureAtt;

    float reelAngleL = 0.0f, reelAngleR = 0.0f;
    // Tape-pack physics: a virtual tape position (inches of tape on the
    // take-up reel) drives both pack radii and both angular rates.
    double tapeOnTakeupIn = 0.0, totalTapeIn = 0.0, totalTapeAreaIn2 = 0.0;
    float packRhoL = 0.78f, packRhoR = 0.70f; // pack outer radius, disc units
    bool lastPlayingSeen = false;
    bool lastBypassSeen = false;
    int lastSpeedSeen = -1;
    juce::int64 lastTimerMs = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (NuReelEditor)
};
