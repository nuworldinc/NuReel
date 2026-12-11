//==============================================================================
/** NuReel bench harness (Duke's verification). Instantiates the real
    processor headless and measures, on synthetic signals:
      1. Bypass is bit-exact.
      2. Drive: THD rises with Drive; low-band (60-120 Hz) energy rises at
         default Drive vs bypass, level-matched (head bump).
      3. HISS knob: hiss floor on silence rises monotonically
         min < default < max, and is ~silent at min.
      4. SPEED: 15 vs 30 ips differ — HF energy above 10 kHz lower at 15,
         low-band bump stronger at 15.
      5. WOW/FLUTTER: at max, zero-crossing timing variance of a steady
         tone is large; at off, ~zero.
      6. TONE: warm vs bright tilts the spectrum (HF/LF ratio drops).
      7. (A/B renders live in NuReelRender — see renders/ + report.)
      8. Stability soak: silence + full-scale noise, no NaN, bounded.
      9. (Editor screenshots live in NuReelShot — see face-pass-shots/.)
    Exit code 0 = all pass. Prints one line per check with numbers.
*/
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_dsp/juce_dsp.h>
#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"
#include <cmath>
#include <cstdio>
#include <vector>

namespace
{
    int failures = 0;
    void check (bool ok, const juce::String& name, const juce::String& detail = {})
    {
        std::printf ("%s  %s%s%s\n", ok ? "PASS" : "FAIL", name.toRawUTF8(),
                     detail.isEmpty() ? "" : "  — ", detail.toRawUTF8());
        std::fflush (stdout);
        if (! ok) ++failures;
    }

    constexpr double SR = 48000.0;

    std::unique_ptr<NuReelProcessor> makeProc()
    {
        auto p = std::make_unique<NuReelProcessor>();
        p->setPlayConfigDetails (2, 2, SR, 512);
        p->prepareToPlay (SR, 512);
        return p;
    }

    enum class Sig { Impulse, Noise, Sine, Silence };

    // Render `seconds` of a synthetic stereo signal through the processor.
    std::vector<std::array<float, 2>> render (NuReelProcessor& p, double seconds, Sig sig,
                                              float amp = 0.5f, double freq = 1000.0)
    {
        int total = (int) (seconds * SR);
        std::vector<std::array<float, 2>> out ((size_t) total);
        juce::AudioBuffer<float> buf (2, 512);
        juce::MidiBuffer midi;
        juce::Random rng (42);
        double phase = 0.0;
        int pos = 0;
        while (pos < total)
        {
            int n = juce::jmin (512, total - pos);
            buf.setSize (2, n, false, false, true);
            buf.clear();
            for (int i = 0; i < n; ++i)
            {
                float s = 0.0f;
                switch (sig)
                {
                    case Sig::Impulse: s = (pos + i == 0) ? amp : 0.0f; break;
                    case Sig::Noise:   s = (rng.nextFloat() * 2.0f - 1.0f) * amp; break;
                    case Sig::Sine:
                        phase += 2.0 * juce::MathConstants<double>::pi * freq / SR;
                        s = (float) (std::sin (phase) * amp);
                        break;
                    case Sig::Silence: s = 0.0f; break;
                }
                buf.setSample (0, i, s);
                buf.setSample (1, i, s);
            }
            p.processBlock (buf, midi);
            for (int i = 0; i < n; ++i)
                out[(size_t) (pos + i)] = { buf.getSample (0, i), buf.getSample (1, i) };
            pos += n;
        }
        return out;
    }

    double rmsOf (const std::vector<std::array<float, 2>>& x, double fromSec = 0.0, double toSec = -1.0, int ch = 0)
    {
        int a = (int) (fromSec * SR);
        int b = toSec < 0 ? (int) x.size() : juce::jmin ((int) (toSec * SR), (int) x.size());
        double acc = 0.0; int cnt = 0;
        for (int i = a; i < b; ++i) { acc += (double) x[(size_t) i][(size_t) ch] * x[(size_t) i][(size_t) ch]; ++cnt; }
        return cnt ? std::sqrt (acc / cnt) : 0.0;
    }

    // Band energy via 8192-point FFT on a steady segment (channel 0).
    double bandEnergy (const std::vector<std::array<float, 2>>& x, double fromSec,
                       double loHz, double hiHz)
    {
        constexpr int fftOrder = 13, fftSize = 1 << fftOrder;
        juce::dsp::FFT fft (fftOrder);
        std::vector<float> data ((size_t) fftSize * 2, 0.0f);
        int start = (int) (fromSec * SR);
        juce::dsp::WindowingFunction<float> win (fftSize, juce::dsp::WindowingFunction<float>::hann);
        for (int i = 0; i < fftSize; ++i)
            data[(size_t) i] = x[(size_t) juce::jmin (start + i, (int) x.size() - 1)][0];
        win.multiplyWithWindowingTable (data.data(), fftSize);
        fft.performFrequencyOnlyForwardTransform (data.data());
        double acc = 0.0;
        int b0 = (int) (loHz * fftSize / SR), b1 = (int) (hiHz * fftSize / SR);
        for (int b = b0; b <= b1 && b < fftSize / 2; ++b) acc += (double) data[(size_t) b] * data[(size_t) b];
        return acc;
    }

    double goertzel (const std::vector<std::array<float, 2>>& x, double fromSec, double toSec, double freq)
    {
        int a = (int) (fromSec * SR), b = juce::jmin ((int) (toSec * SR), (int) x.size());
        double w = 2.0 * juce::MathConstants<double>::pi * freq / SR;
        double coeff = 2.0 * std::cos (w);
        double s0 = 0, s1 = 0, s2 = 0;
        for (int i = a; i < b; ++i)
        {
            s0 = x[(size_t) i][0] + coeff * s1 - s2;
            s2 = s1; s1 = s0;
        }
        return std::sqrt (juce::jmax (0.0, s1 * s1 + s2 * s2 - coeff * s1 * s2));
    }

    // THD of a sine render: harmonics 2..5 over fundamental (Goertzel mags).
    double thdOf (const std::vector<std::array<float, 2>>& x, double freq)
    {
        double fund = goertzel (x, 0.3, 1.0, freq);
        double acc = 0.0;
        for (int h = 2; h <= 5; ++h)
        {
            double m = goertzel (x, 0.3, 1.0, freq * h);
            acc += m * m;
        }
        return fund > 0 ? std::sqrt (acc) / fund : 0.0;
    }

    // Std-dev of zero-crossing intervals (samples) of a steady tone render.
    double zcIntervalStd (const std::vector<std::array<float, 2>>& x, double fromSec, double toSec)
    {
        int a = (int) (fromSec * SR), b = juce::jmin ((int) (toSec * SR), (int) x.size());
        std::vector<double> intervals;
        int last = -1;
        for (int i = a + 1; i < b; ++i)
        {
            if ((x[(size_t) (i - 1)][0] < 0.0f && x[(size_t) i][0] >= 0.0f))
            {
                if (last >= 0) intervals.push_back ((double) (i - last));
                last = i;
            }
        }
        if (intervals.size() < 10) return 0.0;
        double mean = 0.0;
        for (auto v : intervals) mean += v;
        mean /= (double) intervals.size();
        double var = 0.0;
        for (auto v : intervals) var += (v - mean) * (v - mean);
        return std::sqrt (var / (double) intervals.size());
    }

    juce::String dbStr (double lin)
    {
        return juce::String (juce::Decibels::gainToDecibels (juce::jmax (lin, 1.0e-9), -120.0), 1) + " dBFS";
    }

    bool interceptsClicks (juce::Component* c)
    {
        bool self = false, children = false;
        c->getInterceptsMouseClicks (self, children);
        return self;
    }

    juce::TextButton* findButton (juce::Component* root, const juce::String& id)
    {
        for (auto* child : root->getChildren())
        {
            if (child->getComponentID() == id)
                if (auto* b = dynamic_cast<juce::TextButton*> (child)) return b;
            if (auto* found = findButton (child, id)) return found;
        }
        return nullptr;
    }

    // Drives the standalone-transport scenario inside ONE dispatch loop
    // (this JUCE build cannot restart runDispatchLoop after a stop, so the
    // whole click sequence is staged on a timer, like NuReelShot does).
    struct StandaloneDriver : juce::Timer
    {
        StandaloneDriver (NuReelProcessor& p, NuReelEditor& e,
                          juce::TextButton* play, juce::TextButton* stop)
            : proc (p), ed (e), playBtn (play), stopBtn (stop) {}

        NuReelProcessor& proc;
        NuReelEditor& ed;
        juce::TextButton* playBtn;
        juce::TextButton* stopBtn;
        juce::int64 t0 = juce::Time::currentTimeMillis();
        int stage = 0;
        float angleRest = 0.0f, anglePlaying = 0.0f, angleStop1 = 0.0f, angleStop2 = 0.0f;
        bool playingAfterPlay = false, stoppedAfterStop = false;

        void timerCallback() override
        {
            const auto el = juce::Time::currentTimeMillis() - t0;
            if (stage == 0 && el >= 250)
            {
                stage = 1;
                angleRest = ed.getReelAngleForTest();
                playBtn->triggerClick();
            }
            else if (stage == 1 && el >= 1200)
            {
                stage = 2;
                playingAfterPlay = proc.isTransportPlaying() && proc.getStandalonePlaying();
                anglePlaying = ed.getReelAngleForTest();
                stopBtn->triggerClick();
            }
            else if (stage == 2 && el >= 1600)
            {
                stage = 3;
                stoppedAfterStop = ! proc.isTransportPlaying() && ! proc.getStandalonePlaying();
                angleStop1 = ed.getReelAngleForTest();
            }
            else if (stage == 3 && el >= 2100)
            {
                stage = 4;
                angleStop2 = ed.getReelAngleForTest();
                stopTimer();
                if (auto* mm = juce::MessageManager::getInstance()) mm->stopDispatchLoop();
            }
        }
    };
}

int main()
{
    juce::ScopedJuceInitialiser_GUI init;

    // 1. Bypass bit-exact -----------------------------------------------------
    {
        auto p = makeProc();
        p->bypassParam->store (1.0f);
        auto imp = render (*p, 1.0, Sig::Impulse, 0.9f);
        bool exact = std::abs (imp[0][0] - 0.9f) < 1e-7f;
        double rest = 0.0;
        for (size_t i = 1; i < imp.size(); ++i) rest += std::abs (imp[i][0]) + std::abs (imp[i][1]);
        check (exact && rest == 0.0, "1. Bypass bit-exact (impulse in = impulse out, zero tail)",
               "rest energy " + juce::String (rest, 6));
    }

    // 2. Drive: THD rises + head bump -----------------------------------------
    {
        double thd[3]; float drives[3] = { -6.0f, 4.2f, 12.0f };
        for (int k = 0; k < 3; ++k)
        {
            auto p = makeProc();
            p->driveParam->store (drives[k]);
            p->hissParam->store (0.0f);
            p->toneParam->store (0.0f);
            thd[k] = thdOf (render (*p, 1.2, Sig::Sine, 0.5f, 200.0), 200.0);
        }
        check (thd[0] < thd[1] && thd[1] < thd[2] && thd[1] > 0.003,
               "2a. Drive: THD rises with Drive (200 Hz sine, harmonics 2-5)",
               "THD @-6dB " + juce::String (thd[0] * 100.0, 2) + "%, @+4.2 " + juce::String (thd[1] * 100.0, 2)
                   + "%, @+12 " + juce::String (thd[2] * 100.0, 2) + "%");

        // Head bump: white noise, default Drive vs bypass, level-matched.
        auto pb = makeProc();
        pb->bypassParam->store (1.0f);
        auto dry = render (*pb, 2.0, Sig::Noise, 0.4f);
        auto pw = makeProc();
        pw->hissParam->store (0.0f);
        auto wet = render (*pw, 2.0, Sig::Noise, 0.4f);
        double dryRms = rmsOf (dry, 0.3, 1.8), wetRms = rmsOf (wet, 0.3, 1.8);
        double gainMatch = dryRms / juce::jmax (wetRms, 1.0e-9);
        double dryBand = bandEnergy (dry, 0.3, 60.0, 120.0);
        double wetBand = bandEnergy (wet, 0.3, 60.0, 120.0) * gainMatch * gainMatch;
        double bumpDb = juce::Decibels::gainToDecibels (std::sqrt (wetBand / juce::jmax (dryBand, 1.0e-12)));
        check (bumpDb > 0.8, "2b. Head bump: 60-120 Hz energy rises at default Drive vs bypass (level-matched)",
               "low-band delta " + juce::String (bumpDb, 2) + " dB");
    }

    // 3. HISS knob --------------------------------------------------------------
    {
        double floors[3]; float hissVals[3] = { 0.0f, 15.0f, 100.0f };
        const char* names[3] = { "min", "default(15)", "max" };
        for (int k = 0; k < 3; ++k)
        {
            auto p = makeProc();
            p->hissParam->store (hissVals[k]);
            floors[k] = rmsOf (render (*p, 2.0, Sig::Silence), 0.3, 1.9);
            juce::ignoreUnused (names);
        }
        check (floors[0] < 1.0e-5 && floors[1] > floors[0] * 10.0 && floors[2] > floors[1] * 3.0,
               "3. HISS knob: silence floor rises monotonically, ~silent at min",
               "min " + dbStr (floors[0]) + ", default " + dbStr (floors[1]) + ", max " + dbStr (floors[2]));
    }

    // 4. SPEED ------------------------------------------------------------------
    {
        double hf[2], low[2];
        for (int s = 0; s < 2; ++s)
        {
            auto p = makeProc();
            p->speedParam->store ((float) s);
            p->hissParam->store (0.0f);
            auto out = render (*p, 2.0, Sig::Noise, 0.4f);
            double r = rmsOf (out, 0.3, 1.8);
            double norm = 1.0 / juce::jmax (r, 1.0e-9);
            hf[s]  = bandEnergy (out, 0.3, 10000.0, 20000.0) * norm * norm;
            low[s] = bandEnergy (out, 0.3, 60.0, 120.0) * norm * norm;
        }
        double hfDb = juce::Decibels::gainToDecibels (std::sqrt (hf[0] / juce::jmax (hf[1], 1.0e-12)));
        double lowDb = juce::Decibels::gainToDecibels (std::sqrt (low[0] / juce::jmax (low[1], 1.0e-12)));
        check (hfDb < -0.8 && lowDb > 0.4,
               "4. SPEED: 15 ips darker top + stronger bump than 30 ips (level-normalised noise)",
               "HF>10k 15-vs-30 " + juce::String (hfDb, 2) + " dB, 60-120Hz 15-vs-30 " + juce::String (lowDb, 2) + " dB");
    }

    // 5. WOW / FLUTTER ------------------------------------------------------------
    {
        auto po = makeProc();
        po->hissParam->store (0.0f);
        po->wowParam->store (0.0f);
        double offStd = zcIntervalStd (render (*po, 3.0, Sig::Sine, 0.5f, 1000.0), 0.5, 2.9);
        auto pm = makeProc();
        pm->hissParam->store (0.0f);
        pm->wowParam->store (100.0f);
        double maxStd = zcIntervalStd (render (*pm, 3.0, Sig::Sine, 0.5f, 1000.0), 0.5, 2.9);
        check (offStd < 0.05 && maxStd > 0.4,
               "5. WOW/FLUTTER: timing modulation at max, none at off (1 kHz ZC interval std, samples)",
               "off std " + juce::String (offStd, 3) + ", max std " + juce::String (maxStd, 3));
    }

    // 6. TONE ----------------------------------------------------------------------
    {
        double ratio[2]; float tones[2] = { -50.0f, 50.0f };
        for (int k = 0; k < 2; ++k)
        {
            auto p = makeProc();
            p->toneParam->store (tones[k]);
            p->hissParam->store (0.0f);
            p->driveParam->store (-6.0f); // keep saturation near-linear so the tilt reads clean
            auto out = render (*p, 2.0, Sig::Noise, 0.4f);
            double hi = bandEnergy (out, 0.3, 6000.0, 12000.0);
            double lo = bandEnergy (out, 0.3, 100.0, 400.0);
            ratio[k] = hi / juce::jmax (lo, 1.0e-12);
        }
        double tiltDb = juce::Decibels::gainToDecibels (std::sqrt (ratio[0] / juce::jmax (ratio[1], 1.0e-12)));
        check (tiltDb < -2.0, "6. TONE: Warm (-50) has measurably less top vs Bright (+50)",
               "HF/LF ratio warm-vs-bright " + juce::String (tiltDb, 2) + " dB");
    }

    // 7. Character / Texture presets measurably differ ------------------------------
    {
        double thdC[3];
        for (int c = 0; c < 3; ++c)
        {
            auto p = makeProc();
            p->characterParam->store ((float) c);
            p->hissParam->store (0.0f);
            p->toneParam->store (0.0f);
            thdC[c] = thdOf (render (*p, 1.2, Sig::Sine, 0.5f, 200.0), 200.0);
        }
        bool charDiffer = thdC[1] > thdC[0] && std::abs (thdC[2] - thdC[0]) > 0.002;
        check (charDiffer, "7a. TAPE CHARACTER presets measurably differ (THD at default Drive)",
               "Classic " + juce::String (thdC[0] * 100.0, 2) + "%, Rich " + juce::String (thdC[1] * 100.0, 2)
                   + "%, Grit " + juce::String (thdC[2] * 100.0, 2) + "%");

        double hissT[3];
        for (int t = 0; t < 3; ++t)
        {
            auto p = makeProc();
            p->textureParam->store ((float) t);
            p->hissParam->store (50.0f);
            hissT[t] = rmsOf (render (*p, 1.5, Sig::Silence), 0.3, 1.4);
        }
        check (hissT[0] < hissT[1] && hissT[1] < hissT[2],
               "7b. TEXTURE presets scale hiss measurably (Smooth < Grain < Worn, HISS at 50)",
               "Smooth " + dbStr (hissT[0]) + ", Grain " + dbStr (hissT[1]) + ", Worn " + dbStr (hissT[2]));
    }

    // 8. Stability soak --------------------------------------------------------------
    {
        bool ok = true;
        juce::String worst;
        for (int sigI = 0; sigI < 2 && ok; ++sigI)
        {
            auto p = makeProc();
            p->driveParam->store (12.0f);
            p->wowParam->store (100.0f);
            p->hissParam->store (100.0f);
            p->textureParam->store (2.0f);
            p->characterParam->store (1.0f);
            auto out = render (*p, 5.0, sigI == 0 ? Sig::Silence : Sig::Noise, 1.0f);
            for (auto& s : out)
                if (! std::isfinite (s[0]) || ! std::isfinite (s[1])
                    || std::abs (s[0]) > 4.0f || std::abs (s[1]) > 4.0f)
                { ok = false; worst = sigI == 0 ? "silence run" : "full-scale run"; break; }
        }
        check (ok, "8. Stability soak: max drive/wow/hiss, silence + full-scale noise 5 s — finite & bounded",
               worst);
    }

    // 9. Standalone internal transport (v1.0.1 fix) --------------------------------
    {
        auto p = makeProc();
        p->setStandaloneForTest (true);
        const bool startsStopped = ! p->isTransportPlaying() && ! p->getStandalonePlaying();

        std::unique_ptr<juce::AudioProcessorEditor> edBase (p->createEditor());
        auto* ed = static_cast<NuReelEditor*> (edBase.get());
        ed->setSize (1024, 660);

        auto* playBtn = findButton (ed, "play");
        auto* stopBtn = findButton (ed, "stop");
        auto* rewBtn  = findButton (ed, "rew");
        const bool buttonsOk = playBtn != nullptr && stopBtn != nullptr && rewBtn != nullptr;
        const bool clicksOk = buttonsOk && ed->isStandaloneModeForTest()
            && interceptsClicks (playBtn) && interceptsClicks (stopBtn)
            && ! interceptsClicks (rewBtn);
        check (startsStopped && clicksOk,
               "9a. Standalone: starts stopped; PLAY/STOP take clicks, REW stays display-only");

        StandaloneDriver driver { *p, *ed, playBtn, stopBtn };
        driver.startTimer (25);
        if (auto* mm = juce::MessageManager::getInstance()) mm->runDispatchLoop();

        check (driver.playingAfterPlay && driver.anglePlaying > driver.angleRest + 0.5f,
               "9b. Standalone PLAY: internal transport runs and the reels advance",
               "angle rest " + juce::String (driver.angleRest, 3)
                   + " rad -> playing " + juce::String (driver.anglePlaying, 3) + " rad");
        check (driver.stoppedAfterStop && driver.angleStop2 == driver.angleStop1,
               "9d. Standalone STOP: transport halts and the reels freeze",
               "angle after stop " + juce::String (driver.angleStop1, 3)
                   + " rad, 0.5 s later " + juce::String (driver.angleStop2, 3) + " rad");

        // Counter clock: advances off processBlock only while standalone-playing.
        p->setStandalonePlaying (true);
        {
            juce::AudioBuffer<float> buf (2, 512);
            juce::MidiBuffer midi;
            for (int i = 0; i < 94; ++i) { buf.clear(); p->processBlock (buf, midi); }
        }
        const double secsPlaying = p->getTransportSeconds();
        p->setStandalonePlaying (false);
        {
            juce::AudioBuffer<float> buf (2, 512);
            juce::MidiBuffer midi;
            for (int i = 0; i < 94; ++i) { buf.clear(); p->processBlock (buf, midi); }
        }
        check (secsPlaying > 0.9 && p->getTransportSeconds() == secsPlaying,
               "9c. Standalone: counter advances with the audio clock while playing, frozen while stopped",
               "counter after 1 s of blocks " + juce::String (secsPlaying, 3) + " s");
    }

    // 10. Host-path regression: no standalone flag -> v1.0.0 behaviour --------------
    {
        auto p = makeProc();
        bool hostStopped = ! p->isTransportPlaying();
        p->setStandalonePlaying (true); // must be ignored outside the standalone
        {
            juce::AudioBuffer<float> buf (2, 512);
            juce::MidiBuffer midi;
            buf.clear();
            p->processBlock (buf, midi);
        }
        bool flagIgnored = ! p->isTransportPlaying() && p->getTransportSeconds() == 0.0;

        std::unique_ptr<juce::AudioProcessorEditor> edBase (p->createEditor());
        auto* ed = static_cast<NuReelEditor*> (edBase.get());
        ed->setSize (1024, 660);
        auto* playBtn = findButton (ed, "play");
        const bool displayOnly = playBtn != nullptr && ! ed->isStandaloneModeForTest()
            && ! interceptsClicks (playBtn);
        check (hostStopped && flagIgnored && displayOnly,
               "10. Host path unchanged: transport follows the (absent) host only, PLAY stays display-only");
    }

    std::printf ("%s (%d failures)\n", failures == 0 ? "ALL PASS" : "FAILURES PRESENT", failures);
    return failures == 0 ? 0 : 1;
}
