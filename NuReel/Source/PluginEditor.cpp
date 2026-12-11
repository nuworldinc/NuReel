#include "PluginEditor.h"
#include "BinaryData.h"
#include <cmath>

namespace
{
    const juce::Colour gold      { 0xffc9a227 };
    const juce::Colour goldLight { 0xffe8c96a };
    const juce::Colour goldDark  { 0xff7a5c14 };
    const juce::Colour panel     { 0xff17181c };
    const juce::Colour panelEdge { 0xff3a3d45 };
    const juce::Colour ink       { 0xfff2ead2 };
    const juce::Colour greyMid   { 0xff83848a };
    const juce::Colour bypassRed { 0xffff4517 };
    const juce::Colour bypassRedLight { 0xffff7a4d };
    const juce::Colour recRed    { 0xffff3b30 };

    //==========================================================================
    /** Black-and-gold look, same family as NuVerb's: 3D gold rotary knobs
        (radial-gradient metal, rim, cap, pointer) and gradient pills.
        Transport buttons add a "transport" component-ID treatment: lit
        states are driven by the timer, never by clicks. */
    struct NuReelLookAndFeel : public juce::LookAndFeel_V4
    {
        juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override
        {
            return juce::Font (juce::jmin (12.0f, buttonHeight * 0.5f), juce::Font::bold);
        }

        void drawButtonBackground (juce::Graphics& g, juce::Button& b,
                                   const juce::Colour&, bool highlighted, bool down) override
        {
            auto bounds = b.getLocalBounds().toFloat().reduced (0.5f, 0.5f);
            const bool on = b.getToggleState();
            const bool enabled = b.isEnabled();
            const juce::String id = b.getComponentID();
            const bool isBypass = (id == "bypass");
            const bool isRec = (id == "rec");
            juce::Colour top, bottom, border;

            if (! enabled)
            {
                top = juce::Colour (0xff35353b); bottom = juce::Colour (0xff222227);
                border = juce::Colour (0xff55565c);
            }
            else if (isRec && on)
            {
                top = juce::Colour (0xffff6a5e); bottom = juce::Colour (0xffc22318);
                border = juce::Colour (0xffff6a5e);
            }
            else if (isBypass && on)
            {
                top = bypassRedLight; bottom = juce::Colour (0xffe83a0c);
                border = bypassRedLight;
            }
            else if (on || (isBypass && ! on))
            {
                top = goldLight; bottom = gold;
                border = goldLight;
            }
            else
            {
                top = juce::Colour (0xff26272c); bottom = juce::Colour (0xff141518);
                border = panelEdge;
            }
            if (down && enabled) { top = top.darker (0.15f); bottom = bottom.darker (0.15f); }
            if (highlighted && enabled) { top = top.brighter (0.12f); bottom = bottom.brighter (0.08f); }

            g.setGradientFill (juce::ColourGradient (top, bounds.getCentreX(), bounds.getY(),
                                                     bottom, bounds.getCentreX(), bounds.getBottom(), false));
            g.fillRoundedRectangle (bounds, 6.0f);
            g.setColour (juce::Colours::white.withAlpha (enabled ? 0.20f : 0.05f));
            g.drawLine (bounds.getX() + 6.0f, bounds.getY() + 1.0f,
                        bounds.getRight() - 6.0f, bounds.getY() + 1.0f, 1.0f);
            g.setColour (border);
            g.drawRoundedRectangle (bounds, 6.0f, 1.2f);
        }

        void drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                               float sliderPos, float rotaryStartAngle, float rotaryEndAngle,
                               juce::Slider& slider) override
        {
            const bool enabled = slider.isEnabled();
            auto bounds = juce::Rectangle<float> ((float) x, (float) y, (float) width, (float) height);
            const float diameter = juce::jmin (bounds.getWidth(), bounds.getHeight()) - 6.0f;
            if (diameter <= 8.0f) return;
            auto knob = juce::Rectangle<float> (bounds.getCentreX() - diameter * 0.5f,
                                                bounds.getCentreY() - diameter * 0.5f,
                                                diameter, diameter);
            const float cx = knob.getCentreX(), cy = knob.getCentreY();
            const float r = diameter * 0.5f;
            const float angle = rotaryStartAngle + sliderPos * (rotaryEndAngle - rotaryStartAngle);

            g.setColour (juce::Colours::black.withAlpha (0.55f));
            g.fillEllipse (knob.translated (0.0f, 3.0f));

            juce::Path arc;
            arc.addCentredArc (cx, cy, r + 2.5f, r + 2.5f, 0.0f,
                               rotaryStartAngle, rotaryEndAngle, true);
            g.setColour (juce::Colour (0xff0a0a0c));
            g.strokePath (arc, juce::PathStrokeType (3.0f));
            if (sliderPos > 0.001f)
            {
                juce::Path filled;
                filled.addCentredArc (cx, cy, r + 2.5f, r + 2.5f, 0.0f,
                                      rotaryStartAngle, angle, true);
                g.setColour (enabled ? gold : juce::Colour (0xff5a5b61));
                g.strokePath (filled, juce::PathStrokeType (3.0f));
            }

            const juce::Colour hi  = enabled ? goldLight : juce::Colour (0xff9a9ba1);
            const juce::Colour mid = enabled ? gold      : juce::Colour (0xff63646a);
            const juce::Colour lo  = enabled ? goldDark  : juce::Colour (0xff2e2e33);
            g.setGradientFill (juce::ColourGradient (hi, cx - r * 0.45f, cy - r * 0.5f,
                                                     lo, cx + r * 0.55f, cy + r * 0.6f, true));
            g.fillEllipse (knob);
            g.setColour (enabled ? goldDark : juce::Colour (0xff1d1d21));
            g.drawEllipse (knob, 1.4f);

            auto cap = knob.reduced (diameter * 0.16f);
            g.setGradientFill (juce::ColourGradient (mid.brighter (0.25f), cap.getCentreX() - cap.getWidth() * 0.3f, cap.getY(),
                                                     mid.darker (0.3f), cap.getCentreX() + cap.getWidth() * 0.3f, cap.getBottom(), true));
            g.fillEllipse (cap);
            g.setColour (juce::Colours::white.withAlpha (enabled ? 0.28f : 0.08f));
            g.drawEllipse (cap, 1.0f);

            const float px = cx + std::sin (angle) * r * 0.86f;
            const float py = cy - std::cos (angle) * r * 0.86f;
            g.setColour (enabled ? juce::Colour (0xff241a04) : juce::Colour (0xff17171a));
            g.drawLine (cx + std::sin (angle) * r * 0.30f, cy - std::cos (angle) * r * 0.30f,
                        px, py, 3.0f);
            g.setColour (enabled ? juce::Colour (0xff241a04) : juce::Colour (0xff83848a));
            g.fillEllipse (px - 3.0f, py - 3.0f, 6.0f, 6.0f);
        }
    };

    NuReelLookAndFeel& nureelLnf()
    {
        static NuReelLookAndFeel lnf;
        return lnf;
    }

    void styleKnob (juce::Slider& s)
    {
        s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 76, 15);
        s.setColour (juce::Slider::textBoxTextColourId, ink);
        s.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        s.setLookAndFeel (&nureelLnf());
    }
    void styleLabel (juce::Label& l)
    {
        l.setColour (juce::Label::textColourId, gold);
        l.setFont (juce::Font (10.5f, juce::Font::bold));
        l.setJustificationType (juce::Justification::centred);
    }
    void stylePill (juce::TextButton& b)
    {
        b.setClickingTogglesState (true);
        b.setColour (juce::TextButton::buttonColourId, panel);
        b.setColour (juce::TextButton::buttonOnColourId, gold);
        b.setColour (juce::TextButton::textColourOffId, ink);
        b.setColour (juce::TextButton::textColourOnId, juce::Colours::black);
        b.setLookAndFeel (&nureelLnf());
    }
}

//==============================================================================
NuReelEditor::NuReelEditor (NuReelProcessor& p) : AudioProcessorEditor (&p), processor (p)
{
    setSize (1024, 660);

    // Accepted v4 face art, embedded via BinaryData (full-face render).
    faceArt = juce::ImageCache::getFromMemory (BinaryData::face_nureel_png,
                                               BinaryData::face_nureel_pngSize);

    // Reel layers extracted from that same v4 art (pack / flange / hub).
    packImg[0]   = juce::ImageCache::getFromMemory (BinaryData::reel_pack_left_png,
                                                    BinaryData::reel_pack_left_pngSize);
    flangeImg[0] = juce::ImageCache::getFromMemory (BinaryData::reel_flange_left_png,
                                                    BinaryData::reel_flange_left_pngSize);
    hubImg[0]    = juce::ImageCache::getFromMemory (BinaryData::reel_hub_left_png,
                                                    BinaryData::reel_hub_left_pngSize);
    packImg[1]   = juce::ImageCache::getFromMemory (BinaryData::reel_pack_right_png,
                                                    BinaryData::reel_pack_right_pngSize);
    flangeImg[1] = juce::ImageCache::getFromMemory (BinaryData::reel_flange_right_png,
                                                    BinaryData::reel_flange_right_pngSize);
    hubImg[1]    = juce::ImageCache::getFromMemory (BinaryData::reel_hub_right_png,
                                                    BinaryData::reel_hub_right_pngSize);

    // Tape state matching the v4 art: supply (left) pack outer radius
    // 0.78 of the flange, take-up (right) 0.70, hub 0.35 (disc units,
    // measured off the art). Areas -> tape lengths at 2.2 mil thickness
    // on a 10.5-inch (5.25 in radius) flange.
    {
        const double flangeIn = 5.25, hubRho = 0.35, thickIn = 0.0022;
        const double areaL = juce::MathConstants<double>::pi * flangeIn * flangeIn
                             * (0.78 * 0.78 - hubRho * hubRho);
        const double areaR = juce::MathConstants<double>::pi * flangeIn * flangeIn
                             * (0.70 * 0.70 - hubRho * hubRho);
        totalTapeAreaIn2 = areaL + areaR;
        totalTapeIn = totalTapeAreaIn2 / thickIn;
        tapeOnTakeupIn = areaR / thickIn;
    }

    // Bypass pill — sits exactly on the art's BYPASS pill (top-right).
    bypassButton.setComponentID ("bypass");
    bypassButton.setClickingTogglesState (true);
    bypassButton.setColour (juce::TextButton::buttonColourId, gold);
    bypassButton.setColour (juce::TextButton::buttonOnColourId, bypassRed);
    bypassButton.setColour (juce::TextButton::textColourOffId, juce::Colour (0xff241a04));
    bypassButton.setColour (juce::TextButton::textColourOnId, juce::Colours::white);
    bypassButton.setLookAndFeel (&nureelLnf());
    addAndMakeVisible (bypassButton);
    bypassAtt = std::make_unique<ButtonAttachment> (processor.parameters, "bypass", bypassButton);

    // Transport row. In a host this is a STATE DISPLAY ONLY: the buttons
    // never take clicks and never drive the DAW; the timer lights them
    // from the host transport state the processor reads via AudioPlayHead.
    // In the standalone there is no host transport, so PLAY and STOP
    // become real controls driving the processor's internal transport
    // (the timer then lights them from that state, same as a host).
    // REW / REC / F.FWD stay display-only in both cases — REW/F.FWD lamps
    // never light in v1 (hosts don't report scrub) and REC follows the
    // host's record-armed flag, which the standalone does not have.
    standaloneMode = processor.isStandalone();
    static const char* tNames[5] = { "REW", "PLAY", "STOP", "REC", "F.FWD" };
    static const char* tIds[5]   = { "rew", "play", "stop", "rec", "ffwd" };
    for (int i = 0; i < 5; ++i)
    {
        transportButtons[i].setButtonText (tNames[i]);
        transportButtons[i].setComponentID (tIds[i]);
        transportButtons[i].setClickingTogglesState (true);
        const bool isStandaloneTransportControl = standaloneMode && (i == 1 || i == 2);
        if (! isStandaloneTransportControl)
            transportButtons[i].setInterceptsMouseClicks (false, false);
        transportButtons[i].setColour (juce::TextButton::buttonColourId, panel);
        transportButtons[i].setColour (juce::TextButton::buttonOnColourId, gold);
        transportButtons[i].setColour (juce::TextButton::textColourOffId, ink);
        transportButtons[i].setColour (juce::TextButton::textColourOnId, juce::Colours::black);
        if (i == 3) // REC lights red, not gold
        {
            transportButtons[i].setColour (juce::TextButton::buttonOnColourId, recRed);
            transportButtons[i].setColour (juce::TextButton::textColourOnId, juce::Colours::white);
        }
        transportButtons[i].setLookAndFeel (&nureelLnf());
        addAndMakeVisible (transportButtons[i]);
    }
    if (standaloneMode)
    {
        // Standalone internal transport: PLAY starts the internal clock,
        // STOP halts it. The timer below reads the same processor state
        // either way, so the lamps, counter and reel animation follow
        // these clicks exactly as they follow a host's transport.
        transportButtons[1].onClick = [this] { processor.setStandalonePlaying (true); };
        transportButtons[2].onClick = [this] { processor.setStandalonePlaying (false); };
    }
    counterLabel.setText ("00:00", juce::dontSendNotification);
    counterLabel.setFont (juce::Font (juce::Font::getDefaultMonospacedFontName(), 22.0f, juce::Font::bold));
    counterLabel.setColour (juce::Label::textColourId, juce::Colour (0xffffc46b));
    counterLabel.setColour (juce::Label::backgroundColourId, juce::Colour (0xff0a0a0c));
    counterLabel.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (counterLabel);

    // Speed selector — real buttons over the art's SPEED pair.
    speedButtons[0].setButtonText ("15 ips");
    speedButtons[1].setButtonText ("30 ips");
    for (int i = 0; i < 2; ++i)
    {
        stylePill (speedButtons[i]);
        speedButtons[i].setRadioGroupId (2001);
        speedButtons[i].onClick = [this, i] { if (speedButtons[i].getToggleState()) setChoiceParam ("speed", i); };
        addAndMakeVisible (speedButtons[i]);
    }

    // Character / Texture preset pills (functional selectors).
    characterBox.addItemList ({ "Classic", "Rich", "Grit" }, 1);
    textureBox.addItemList ({ "Smooth", "Grain", "Worn" }, 1);
    for (auto* box : { &characterBox, &textureBox })
    {
        box->setColour (juce::ComboBox::backgroundColourId, panel);
        box->setColour (juce::ComboBox::textColourId, ink);
        box->setColour (juce::ComboBox::outlineColourId, gold);
        box->setColour (juce::ComboBox::arrowColourId, gold);
        addAndMakeVisible (*box);
    }
    characterAtt = std::make_unique<ComboAttachment> (processor.parameters, "character", characterBox);
    textureAtt   = std::make_unique<ComboAttachment> (processor.parameters, "texture", textureBox);

    // Strip knobs — DRIVE / TONE / WOW-FLUTTER / HISS / OUTPUT, all the
    // same size and style. HISS is a real knob wired to the hiss parameter.
    styleKnob (driveSlider); styleKnob (toneSlider); styleKnob (wowSlider);
    styleKnob (hissSlider);  styleKnob (outputSlider);
    driveAtt  = std::make_unique<SliderAttachment> (processor.parameters, "drive", driveSlider);
    toneAtt   = std::make_unique<SliderAttachment> (processor.parameters, "tone", toneSlider);
    wowAtt    = std::make_unique<SliderAttachment> (processor.parameters, "wow", wowSlider);
    hissAtt   = std::make_unique<SliderAttachment> (processor.parameters, "hiss", hissSlider);
    outputAtt = std::make_unique<SliderAttachment> (processor.parameters, "output", outputSlider);
    for (auto* s : { &driveSlider, &toneSlider, &wowSlider, &hissSlider, &outputSlider })
        addAndMakeVisible (*s);

    driveSlider.setTextValueSuffix ({});
    driveSlider.textFromValueFunction = [] (double v) {
        return (v >= 0 ? "+" : "") + juce::String (v, 1);
    };
    toneSlider.textFromValueFunction = [] (double v) {
        if (v <= -34.0) return juce::String ("Deep Warm");
        if (v <= -8.0)  return juce::String ("Warm");
        if (v <= 8.0)   return juce::String ("Neutral");
        if (v <= 34.0)  return juce::String ("Bright");
        return juce::String ("Very Bright");
    };
    wowSlider.textFromValueFunction = [] (double v) {
        return v < 0.05 ? juce::String ("- OFF") : juce::String (juce::roundToInt (v)) + " %";
    };
    hissSlider.textFromValueFunction = [] (double v) {
        if (v < 0.05)  return juce::String ("OFF");
        if (v <= 33.0) return juce::String ("- LOW");
        if (v <= 66.0) return juce::String ("MED");
        return juce::String ("HIGH");
    };
    outputSlider.textFromValueFunction = [] (double v) {
        return juce::String (v, 1) + " dB";
    };

    styleLabel (driveLabel); styleLabel (toneLabel); styleLabel (wowLabel);
    styleLabel (hissLabel);  styleLabel (outputLabel); styleLabel (speedLabel);
    styleLabel (characterLabel); styleLabel (textureLabel);
    for (auto* l : { &driveLabel, &toneLabel, &wowLabel, &hissLabel, &outputLabel,
                     &speedLabel, &characterLabel, &textureLabel })
        addAndMakeVisible (*l);

    lastTimerMs = juce::Time::currentTimeMillis();
    startTimerHz (30);
    timerCallback();
}

void NuReelEditor::setChoiceParam (const juce::String& id, int index)
{
    if (auto* param = processor.parameters.getParameter (id))
    {
        auto range = param->getNormalisableRange();
        param->setValueNotifyingHost (range.convertTo0to1 ((float) index));
    }
}

void NuReelEditor::timerCallback()
{
    ++timerCallCount;
    const juce::int64 now = juce::Time::currentTimeMillis();
    const float dt = juce::jlimit (0.0f, 0.1f, (float) (now - lastTimerMs) / 1000.0f);
    lastTimerMs = now;

    const bool playing = processor.isTransportPlaying() && ! processor.isBypassed();
    const bool hostPlaying = processor.isTransportPlaying();
    if (playing && dt > 0.0f)
    {
        // Tape physics: tape leaves the supply (left) pack and winds onto
        // the take-up (right) pack. Each reel's angular rate is the tape
        // speed over its CURRENT pack radius, so the supply speeds up as
        // it empties and the take-up slows as it fills — opposite trends,
        // exactly like the real machine. 30 ips runs tape twice as fast.
        const double ips = (*processor.speedParam > 0.5f) ? 30.0 : 15.0;
        tapeOnTakeupIn = juce::jlimit (0.0, totalTapeIn, tapeOnTakeupIn + ips * (double) dt);

        const double flangeIn = 5.25, hubRho = 0.35, thickIn = 0.0022;
        const double hubIn2 = (hubRho * flangeIn) * (hubRho * flangeIn);
        const double areaR = tapeOnTakeupIn * thickIn;
        const double areaL = totalTapeAreaIn2 - areaR;
        packRhoR = (float) juce::jlimit (0.36, 0.94,
                        std::sqrt (areaR / juce::MathConstants<double>::pi + hubIn2) / flangeIn);
        packRhoL = (float) juce::jlimit (0.36, 0.94,
                        std::sqrt (areaL / juce::MathConstants<double>::pi + hubIn2) / flangeIn);

        // Positive angle = counterclockwise on screen (tape travelling
        // left to right along the bottom path) for BOTH reels.
        reelAngleL += (float) (ips / ((double) packRhoL * flangeIn) * (double) dt);
        reelAngleR += (float) (ips / ((double) packRhoR * flangeIn) * (double) dt);
    }

    // Transport display follows the effective transport state (the host's
    // in a DAW; the internal standalone transport in the standalone app):
    // PLAY while playing, STOP while stopped, REC only when the host
    // reports record-armed.
    transportButtons[1].setToggleState (hostPlaying, juce::dontSendNotification);
    transportButtons[2].setToggleState (! hostPlaying, juce::dontSendNotification);
    transportButtons[3].setToggleState (processor.isTransportRecording(), juce::dontSendNotification);
    transportButtons[0].setToggleState (false, juce::dontSendNotification);
    transportButtons[4].setToggleState (false, juce::dontSendNotification);

    const double secs = processor.getTransportSeconds();
    const int totalSec = (int) secs;
    counterLabel.setText (juce::String::formatted ("%02d:%02d", totalSec / 60, totalSec % 60),
                          juce::dontSendNotification);

    const int speed = (int) *processor.speedParam;
    if (speed != lastSpeedSeen)
    {
        lastSpeedSeen = speed;
        for (int i = 0; i < 2; ++i)
            speedButtons[i].setToggleState (i == speed, juce::dontSendNotification);
    }

    const bool bypass = processor.isBypassed();
    if (bypass != lastBypassSeen)
    {
        lastBypassSeen = bypass;
        bypassButton.setToggleState (bypass, juce::dontSendNotification);
        for (auto* s : { &driveSlider, &toneSlider, &wowSlider, &hissSlider, &outputSlider })
            s->setEnabled (! bypass);
        for (int i = 0; i < 2; ++i) speedButtons[i].setEnabled (! bypass);
        characterBox.setEnabled (! bypass);
        textureBox.setEnabled (! bypass);
    }

    repaint();
}

//==============================================================================
void NuReelEditor::resized()
{
    bypassButton.setBounds (898, 18, 104, 32);

    // Transport row over the art's transport buttons + counter.
    transportButtons[0].setBounds (128, 456, 96, 36);   // REW
    transportButtons[1].setBounds (230, 456, 92, 36);   // PLAY
    transportButtons[2].setBounds (328, 456, 94, 36);   // STOP
    transportButtons[3].setBounds (438, 456, 84, 36);   // REC
    transportButtons[4].setBounds (528, 456, 100, 36);  // F.FWD
    counterLabel.setBounds (664, 456, 140, 36);

    // Bottom control strip (panel painted in paint(), y 498..660).
    characterLabel.setBounds (16, 504, 156, 14);
    characterBox.setBounds (20, 540, 148, 28);
    textureLabel.setBounds (872, 504, 136, 14);
    textureBox.setBounds (876, 540, 132, 28);

    auto placeKnob = [] (juce::Slider& s, juce::Label& l, int centreX) {
        l.setBounds (centreX - 44, 504, 88, 14);
        s.setBounds (centreX - 34, 518, 68, 84);
    };
    placeKnob (driveSlider, driveLabel, 216);
    placeKnob (toneSlider, toneLabel, 300);
    placeKnob (wowSlider, wowLabel, 384);
    placeKnob (hissSlider, hissLabel, 468);   // HISS — real knob, same size/style
    placeKnob (outputSlider, outputLabel, 764);

    speedLabel.setBounds (518, 504, 100, 14);
    speedButtons[0].setBounds (522, 540, 44, 28);
    speedButtons[1].setBounds (570, 540, 44, 28);
}

//==============================================================================
void NuReelEditor::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds();

    // Accepted v4 face art, full-bleed.
    if (faceArt.isValid())
        g.drawImage (faceArt, bounds.toFloat(), juce::RectanglePlacement::fillDestination);
    else
        g.fillAll (juce::Colour (0xff101114));

    // The reels genuinely rotate, built from layers of the v4 art itself.
    drawReelAssembly (g, 0);
    drawReelAssembly (g, 1);

    drawStripPanel (g);
    drawMeters (g);
}

namespace
{
    // Reel geometry in ART pixels (face art is 1984x1280). Centres and
    // radii were measured off the approved v4 art's flange rims; each
    // layer PNG is the art cropped to (boxX, boxY, boxW, boxH).
    struct ReelGeom { float cx, cy, rx, ry, boxX, boxY, boxW, boxH; };
    const ReelGeom reelGeom[2] = {
        { 542.0f,  400.0f, 425.0f, 290.0f,   97.0f, 90.0f, 890.0f, 620.0f }, // supply (left)
        { 1445.0f, 402.0f, 422.0f, 288.0f, 1003.0f, 94.0f, 884.0f, 616.0f }, // take-up (right)
    };
    const float artW = 1984.0f, artH = 1280.0f;
    // The pack layers' alpha edge sits at this disc radius; the drawn
    // pack scale maps it onto the reel's current physical pack radius.
    const float packLayerEdge = 0.96f;

    // Draw one layer image rotated by `angle` (radians, counterclockwise
    // on screen) in DISC space: the layer is normalised by the reel radii,
    // rotated, optionally scaled (pack growth/shrinkage), then mapped to
    // the editor. Rotation in disc space keeps the perspective ellipse
    // correct — the reel turns like a rigid disc seen at an angle.
    void drawLayerRotated (juce::Graphics& g, const juce::Image& img, const ReelGeom& geo,
                           float angle, float scale, float sx, float sy)
    {
        if (! img.isValid()) return;
        const float cth = std::cos (angle), sth = std::sin (angle);
        const float ex = geo.rx * sx, ey = geo.ry * sy;              // editor radii
        const float Cx = geo.cx * sx, Cy = geo.cy * sy;              // editor centre
        const float cax = geo.cx - geo.boxX, cay = geo.cy - geo.boxY; // centre in layer px
        const float m00 = ex * scale * cth / geo.rx;
        const float m01 = ex * scale * sth / geo.ry;
        const float m10 = -ey * scale * sth / geo.rx;
        const float m11 = ey * scale * cth / geo.ry;
        const float tx = Cx - (m00 * cax + m01 * cay);
        const float ty = Cy - (m10 * cax + m11 * cay);
        g.drawImageTransformed (img, juce::AffineTransform (m00, m01, tx, m10, m11, ty), false);
    }
}

void NuReelEditor::drawReelAssembly (juce::Graphics& g, int reelIndex)
{
    const auto& geo = reelGeom[reelIndex];
    const float sx = (float) getWidth() / artW;
    const float sy = (float) getHeight() / artH;
    const float angle = reelIndex == 0 ? reelAngleL : reelAngleR;
    const float packScale = (reelIndex == 0 ? packRhoL : packRhoR) / packLayerEdge;
    const float Cx = geo.cx * sx, Cy = geo.cy * sy;
    const float ex = geo.rx * sx, ey = geo.ry * sy;

    // 1) The empty reel well: a dark annulus under the pack, so where the
    //    pack has wound down (or not yet wound up) the window reads as a
    //    deep empty well, like the art. Inside disc radius 0.52 the hub
    //    and flange cover everything, so the well starts there.
    {
        juce::Path well;
        well.addEllipse (Cx - ex, Cy - ey, ex * 2.0f, ey * 2.0f);
        well.addEllipse (Cx - ex * 0.52f, Cy - ey * 0.52f, ex * 1.04f, ey * 1.04f);
        well.setUsingNonZeroWinding (false);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff1f150d), Cx, Cy,
                                                 juce::Colour (0xff070403), Cx + ex, Cy, true));
        g.fillPath (well);
    }

    // 2) The tape pack itself — the art's real pack texture, rotating at
    //    this reel's own angle, scaled to its current pack radius so the
    //    thick pack stays visible THROUGH the flange cutouts.
    drawLayerRotated (g, packImg[reelIndex], geo, angle, packScale, sx, sy);

    // 3) The flange — spokes, rim and web from the art, rotating rigidly
    //    with the pack; its windows are punched transparent in the layer.
    drawLayerRotated (g, flangeImg[reelIndex], geo, angle, 1.0f, sx, sy);

    // 4) The gold hub — a smooth cylinder on the spindle axis: under fixed
    //    light its look is spin-invariant, so it is drawn static from the
    //    art (rotating its picture would make it tumble). The rotating
    //    web holes and spokes around it carry the spin at the centre.
    if (hubImg[reelIndex].isValid())
        g.drawImage (hubImg[reelIndex],
                     juce::Rectangle<float> (geo.boxX * sx, geo.boxY * sy,
                                             geo.boxW * sx, geo.boxH * sy),
                     juce::RectanglePlacement::fillDestination);
}

void NuReelEditor::drawStripPanel (juce::Graphics& g)
{
    // Our own brushed black-and-gold strip panel over the art's strip: this
    // is where the REAL controls live (the art's strip was drawn without a
    // HISS knob; this panel seats one, same size/style as the rest).
    auto strip = juce::Rectangle<float> (0.0f, 498.0f, (float) getWidth(), 162.0f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff1b1c20), 0.0f, strip.getY(),
                                             juce::Colour (0xff0b0b0d), 0.0f, strip.getBottom(), false));
    g.fillRect (strip);
    for (int y = (int) strip.getY(); y < (int) strip.getBottom(); y += 2)
    {
        float n = std::fmod (std::abs (std::sin ((double) y * 12.9898) * 43758.5453), 1.0);
        g.setColour (juce::Colours::white.withAlpha (0.010f + 0.016f * (float) n));
        g.drawHorizontalLine (y, 0.0f, (float) getWidth());
    }
    g.setColour (gold.withAlpha (0.85f));
    g.drawLine (0.0f, strip.getY() + 0.5f, (float) getWidth(), strip.getY() + 0.5f, 1.4f);
    g.setColour (gold.withAlpha (0.4f));
    g.drawLine (10.0f, 612.0f, (float) getWidth() - 10.0f, 612.0f, 1.0f);

    const bool bypass = processor.isBypassed();
    const juce::String bullet = " " + juce::String::charToString ((juce::juce_wchar) 0x2022) + " ";
    g.setColour (bypass ? greyMid : gold);
    g.setFont (juce::Font (10.5f, juce::Font::bold));
    g.drawText ("SAMPLE RATE 48kHz" + bullet + "32-bit" + bullet + "STEREO",
                16, 622, 300, 16, juce::Justification::centredLeft);
    g.drawText ("NuMic > NuVox > NuReel > NuShine",
                362, 622, 300, 16, juce::Justification::centred);
    g.drawText ("NuReel v1.0.1" + bullet + "by Nu Legacy",
                708, 622, 300, 16, juce::Justification::centredRight);
    g.setFont (juce::Font (8.5f, juce::Font::bold));
    g.drawText ("LEVEL MATCHED", 700, 603, 128, 10, juce::Justification::centred);
}

void NuReelEditor::drawMeters (juce::Graphics& g)
{
    const bool bypass = processor.isBypassed();

    // VU meter (from the art's strip position): needle follows the louder
    // channel peak.
    auto vu = juce::Rectangle<float> (632.0f, 522.0f, 84.0f, 66.0f);
    g.setColour (juce::Colour (0xff0d0d10));
    g.fillRoundedRectangle (vu, 4.0f);
    g.setColour (bypass ? panelEdge : gold);
    g.drawRoundedRectangle (vu, 4.0f, 1.2f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff7e3b0), vu.getX(), vu.getY(),
                                             juce::Colour (0xffe9c979), vu.getX(), vu.getBottom(), false));
    g.fillRoundedRectangle (vu.reduced (3.0f), 3.0f);
    const float peak = juce::jmax (processor.getPeak (0), processor.getPeak (1));
    const float db = juce::Decibels::gainToDecibels (juce::jmax (peak, 1.0e-5f), -60.0f);
    const float frac = juce::jlimit (0.0f, 1.0f, (db + 40.0f) / 43.0f);
    const float ang = -0.7f + frac * 1.4f;
    const float nx = vu.getCentreX(), ny = vu.getBottom() - 8.0f;
    g.setColour (juce::Colour (0xff8a1f1f));
    g.drawLine (nx, ny, nx + std::sin (ang) * 44.0f, ny - std::cos (ang) * 44.0f, 1.6f);
    g.setColour (juce::Colour (0xff3a2c10));
    g.setFont (juce::Font (9.0f, juce::Font::bold));
    g.drawText ("VU", vu.getX(), vu.getBottom() - 16.0f, vu.getWidth(), 10.0f, juce::Justification::centred);

    // L/R bar meters beside OUTPUT, as on the face.
    for (int ch = 0; ch < 2; ++ch)
    {
        auto bar = juce::Rectangle<float> (818.0f + (float) ch * 22.0f, 522.0f, 13.0f, 66.0f);
        g.setColour (juce::Colour (0xff0d0d10));
        g.fillRoundedRectangle (bar, 3.0f);
        g.setColour (panelEdge);
        g.drawRoundedRectangle (bar, 3.0f, 1.0f);
        const float pdb = juce::Decibels::gainToDecibels (juce::jmax (processor.getPeak (ch), 1.0e-5f), -60.0f);
        const float hfrac = juce::jlimit (0.0f, 1.0f, (pdb + 48.0f) / 48.0f);
        auto lit = bar.reduced (2.0f);
        lit = lit.removeFromBottom (lit.getHeight() * hfrac);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffff5347), bar.getX(), bar.getY(),
                                                 juce::Colour (0xff57d94d), bar.getX(), bar.getBottom(), false));
        if (! bypass) g.fillRoundedRectangle (lit, 2.0f);
        g.setColour (gold);
        g.setFont (juce::Font (9.0f, juce::Font::bold));
        g.drawText (ch == 0 ? "L" : "R", (int) bar.getX() - 2, 590, 17, 10, juce::Justification::centred);
    }
}
