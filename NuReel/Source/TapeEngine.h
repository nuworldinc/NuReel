#pragma once

#include <juce_dsp/juce_dsp.h>
#include <cmath>
#include <vector>

//==============================================================================
/** NuReel tape engine — 2-inch reel-to-reel character for vocals.

    Chain (per sample, per channel):
      input -> wow/flutter (modulated delay, only when amount > 0)
            -> head bump (peaking, speed-dependent)
            -> tone tilt (low shelf + high shelf)
            -> harmonic saturation (tanh with asymmetry = even harmonics,
               drive-scaled) with soft-clip glue
            -> top rolloff (speed-dependent low-pass)
            -> tape hiss (post-saturation, hiss-level scaled, shaped noise)
            -> output gain

    Preset voicings (Victor's choices, documented in README):
      TAPE CHARACTER (saturation voicing):
        Classic — drive mult 1.00, asymmetry 0.08 (the reference tape voice)
        Rich    — drive mult 1.30, asymmetry 0.18 (fatter, more 2nd harmonic)
        Grit    — drive mult 0.85, asymmetry 0.03, harder glue clip (leaner,
                  harder-kneed)
      TEXTURE (hiss / wow character):
        Smooth  — hiss x0.7, wow x0.7, full top
        Grain   — hiss x1.3, wow x1.0, full top
        Worn    — hiss x1.8, wow x1.6, extra top rolloff (cutoff x0.7)
*/
class TapeEngine
{
public:
    enum Character { Classic = 0, Rich, Grit };
    enum Texture   { Smooth = 0, Grain, Worn };
    enum Speed     { Ips15 = 0, Ips30 };

    struct Settings
    {
        float driveDb   = 4.2f;    // -6..+12
        float tone      = -20.0f;  // -50..+50, negative = warm
        float wowPct    = 0.0f;    // 0..100, 0 = off
        float hissPct   = 15.0f;   // 0..100, 0 = silent
        float outputDb  = 0.0f;    // -12..+12
        int   speed     = Ips15;
        int   character = Classic;
        int   texture   = Smooth;
    };

    void prepare (double sr)
    {
        sampleRate = sr;
        for (int ch = 0; ch < 2; ++ch)
        {
            delayBuf[(size_t) ch].assign (delaySize, 0.0f);
            hissLp[(size_t) ch] = 0.0f;
        }
        writePos = 0;
        wowPhase = 0.0;
        flutterPhase = 0.0;
        settingsDirty = true;
        updateDerived();
    }

    void setSettings (const Settings& s)
    {
        if (s.driveDb == settings.driveDb && s.tone == settings.tone
            && s.wowPct == settings.wowPct && s.hissPct == settings.hissPct
            && s.outputDb == settings.outputDb && s.speed == settings.speed
            && s.character == settings.character && s.texture == settings.texture)
            return;
        settings = s;
        settingsDirty = true;
        updateDerived();
    }

    const Settings& getSettings() const { return settings; }

    void processSample (float& l, float& r)
    {
        float ch[2] = { l, r };
        for (int c = 0; c < 2; ++c)
        {
            float x = ch[c];

            // Wow / flutter: modulated delay (pitch wobble). Bypassed
            // entirely at amount 0 so "off" is measurably off.
            if (wowDepthSamples > 0.05f)
            {
                auto& buf = delayBuf[(size_t) c];
                buf[(size_t) writePos] = x;
                double delay = wowBaseSamples
                    + wowDepthSamples * (0.65 * std::sin (wowPhase)
                                       + 0.35 * std::sin (flutterPhase));
                double readPos = (double) writePos - delay;
                while (readPos < 0.0) readPos += delaySize;
                int i0 = (int) readPos;
                float frac = (float) (readPos - i0);
                float a = buf[(size_t) i0];
                float b = buf[(size_t) ((i0 + 1) % delaySize)];
                x = a + frac * (b - a);
            }

            // Head bump + tone tilt (pre-saturation, like a real tape path).
            x = bump[(size_t) c].processSample (x);
            x = toneLow[(size_t) c].processSample (x);
            x = toneHigh[(size_t) c].processSample (x);

            // Harmonic saturation: asymmetric tanh. Small-signal gain is
            // normalised to ~unity so Drive adds harmonics and compression,
            // not raw level; the residual loudness change is what the
            // OUTPUT level-match knob is for.
            {
                float y = (std::tanh (satK * x + satAsym) - satAsymTan) * satNorm;
                if (settings.character == Grit)
                    y = std::tanh (1.8f * y) * 0.62f; // harder glue knee
                x = y;
            }

            // Top rolloff (15 ips rolls earlier than 30 ips).
            x = rolloff[(size_t) c].processSample (x);

            // Tape hiss: shaped (one-pole low-passed) white noise, added
            // post-saturation. Exactly zero at HISS minimum.
            if (hissAmp > 0.0f)
            {
                float white = rng[(size_t) c].nextFloat() * 2.0f - 1.0f;
                hissLp[(size_t) c] += 0.32f * (white - hissLp[(size_t) c]);
                x += hissLp[(size_t) c] * hissAmp * 3.0f; // LP cuts noise power; restore scale
            }

            ch[c] = x * outputGain;
        }

        l = ch[0]; r = ch[1];

        // Advance shared transport of the wow/flutter LFOs + delay write head.
        if (wowDepthSamples > 0.05f)
        {
            writePos = (writePos + 1) % delaySize;
            wowPhase     += 2.0 * juce::MathConstants<double>::pi * 0.6 / sampleRate;
            flutterPhase += 2.0 * juce::MathConstants<double>::pi * 5.7 / sampleRate;
            if (wowPhase > 1e4) wowPhase = std::fmod (wowPhase, 2.0 * juce::MathConstants<double>::pi);
            if (flutterPhase > 1e4) flutterPhase = std::fmod (flutterPhase, 2.0 * juce::MathConstants<double>::pi);
        }
    }

private:
    void updateDerived()
    {
        if (! settingsDirty) return;
        settingsDirty = false;

        static const float charK[3]    = { 1.00f, 1.30f, 0.85f };
        static const float charAsym[3] = { 0.08f, 0.18f, 0.03f };
        static const float texHiss[3]  = { 0.7f, 1.3f, 1.8f };
        static const float texWow[3]   = { 0.7f, 1.0f, 1.6f };

        const int chi = juce::jlimit (0, 2, settings.character);
        const int txi = juce::jlimit (0, 2, settings.texture);
        const float driveNorm = juce::jlimit (0.0f, 1.0f, (settings.driveDb + 6.0f) / 18.0f);
        const bool is15 = (settings.speed == Ips15);

        // Saturation.
        satK = 1.0f + driveNorm * charK[chi] * 7.0f;
        satAsym = charAsym[chi] * driveNorm;
        satAsymTan = std::tanh (satAsym);
        float sech2 = 1.0f - satAsymTan * satAsymTan;
        satNorm = 1.0f / (satK * juce::jmax (0.2f, sech2));

        // Head bump at 90 Hz: 15 ips bumps harder than 30 ips, grows with Drive.
        const float bumpDb = (is15 ? 1.6f : 0.7f) + driveNorm * (is15 ? 2.2f : 1.1f);
        // Top rolloff: 15 ips ~12 kHz, 30 ips ~18 kHz; Worn texture pulls it in.
        float rollHz = is15 ? 12000.0f : 18000.0f;
        if (txi == Worn) rollHz *= 0.7f;
        // Tone tilt: warm (negative) cuts top, adds body.
        const float toneNorm = juce::jlimit (-1.0f, 1.0f, settings.tone / 50.0f);
        const float highShelfDb = toneNorm * 6.0f; // warm (negative) cuts top; bright boosts it
        const float lowShelfDb  = -toneNorm * 3.0f;

        using Coefs = juce::dsp::IIR::Coefficients<float>;
        auto bumpCoefs  = Coefs::makePeakFilter (sampleRate, 90.0f, 0.8f, juce::Decibels::decibelsToGain (bumpDb));
        auto lowCoefs   = Coefs::makeLowShelf (sampleRate, 220.0f, 0.7f, juce::Decibels::decibelsToGain (lowShelfDb));
        auto highCoefs  = Coefs::makeHighShelf (sampleRate, 6000.0f, 0.7f, juce::Decibels::decibelsToGain (highShelfDb));
        auto rollCoefs  = Coefs::makeLowPass (sampleRate, rollHz, 0.55f);
        for (int c = 0; c < 2; ++c)
        {
            *bump[(size_t) c].coefficients = *bumpCoefs;
            *toneLow[(size_t) c].coefficients = *lowCoefs;
            *toneHigh[(size_t) c].coefficients = *highCoefs;
            *rolloff[(size_t) c].coefficients = *rollCoefs;
        }

        // Wow/flutter depth: up to ~4.5 ms of delay swing at max (scaled by
        // texture), riding on a 12 ms base delay.
        const float wowNorm = juce::jlimit (0.0f, 1.0f, settings.wowPct / 100.0f);
        wowBaseSamples = (float) (0.012 * sampleRate);
        wowDepthSamples = wowNorm * wowNorm * texWow[txi] * (float) (0.0045 * sampleRate);

        // Hiss amplitude (pre-shaping). Squared law so the low end of the
        // knob is fine; default 15% lands low, per spec ("- LOW").
        const float hissNorm = juce::jlimit (0.0f, 1.0f, settings.hissPct / 100.0f);
        hissAmp = hissNorm * hissNorm * 0.055f * texHiss[txi];

        outputGain = juce::Decibels::decibelsToGain (settings.outputDb);
    }

    Settings settings;
    bool settingsDirty = true;
    double sampleRate = 48000.0;

    juce::dsp::IIR::Filter<float> bump[2], toneLow[2], toneHigh[2], rolloff[2];

    float satK = 1.0f, satAsym = 0.0f, satAsymTan = 0.0f, satNorm = 1.0f;
    float outputGain = 1.0f;
    float hissAmp = 0.0f;
    float hissLp[2] = { 0.0f, 0.0f };
    juce::Random rng[2] { juce::Random (12345), juce::Random (67890) };

    static constexpr int delaySize = 8192; // > 12 ms base + depth at 192 kHz too
    std::vector<float> delayBuf[2];
    int writePos = 0;
    float wowBaseSamples = 0.0f, wowDepthSamples = 0.0f;
    double wowPhase = 0.0, flutterPhase = 0.0;
};
