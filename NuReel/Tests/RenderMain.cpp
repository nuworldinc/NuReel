//==============================================================================
/** Offline renderer for bench item 7: level-matched A/B renders of the
    house test vocal through NuReel at DEFAULT settings.
      Pass 1 renders at defaults and measures the loudness (RMS) delta vs
      the raw vocal; pass 2 re-renders with the OUTPUT knob trimmed by that
      delta (the plugin's own level-match control), and the final delta is
      printed — the pair must land within 0.5 dB.
    Usage: NuReelRender <in.wav> <outPrefix>
    Writes <outPrefix>--raw.wav and <outPrefix>--default-level-matched.wav */
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include "../Source/PluginProcessor.h"
#include <cstdio>
#include <cmath>

static juce::AudioBuffer<float> renderThrough (NuReelProcessor& proc, const juce::AudioBuffer<float>& in)
{
    juce::AudioBuffer<float> work (2, in.getNumSamples());
    work.copyFrom (0, 0, in, 0, 0, in.getNumSamples());
    if (in.getNumChannels() > 1) work.copyFrom (1, 0, in, 1, 0, in.getNumSamples());
    else work.copyFrom (1, 0, in, 0, 0, in.getNumSamples());

    juce::MidiBuffer midi;
    int total = work.getNumSamples();
    for (int pos = 0; pos < total; pos += 512)
    {
        int n = juce::jmin (512, total - pos);
        juce::AudioBuffer<float> sub (work.getArrayOfWritePointers(), 2, pos, n);
        proc.processBlock (sub, midi);
    }
    return work;
}

static double rmsDb (const juce::AudioBuffer<float>& b)
{
    double acc = 0.0; int cnt = 0;
    for (int ch = 0; ch < b.getNumChannels(); ++ch)
    {
        auto* d = b.getReadPointer (ch);
        for (int i = 0; i < b.getNumSamples(); ++i) { acc += (double) d[i] * d[i]; ++cnt; }
    }
    return cnt ? juce::Decibels::gainToDecibels (std::sqrt (acc / cnt), -120.0) : -120.0;
}

static bool writeWav (const juce::AudioBuffer<float>& buf, double sr, const juce::File& outFile)
{
    outFile.deleteFile();
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::AudioFormatWriter> writer (
        wav.createWriterFor (new juce::FileOutputStream (outFile), sr, 2, 24, {}, 0));
    if (writer == nullptr) return false;
    return writer->writeFromAudioSampleBuffer (buf, 0, buf.getNumSamples());
}

int main (int argc, char* argv[])
{
    juce::ScopedJuceInitialiser_GUI init;
    if (argc < 3) { std::printf ("usage: NuReelRender <in.wav> <outPrefix>\n"); return 2; }
    juce::File inFile (juce::String (argv[1]).unquoted());
    juce::String prefix (argv[2]);

    juce::AudioFormatManager fm;
    fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader (fm.createReaderFor (inFile));
    if (reader == nullptr) { std::printf ("cannot read %s\n", inFile.getFullPathName().toRawUTF8()); return 2; }
    juce::AudioBuffer<float> in ((int) reader->numChannels, (int) reader->lengthInSamples);
    reader->read (&in, 0, (int) reader->lengthInSamples, 0, true, true);
    const double sr = reader->sampleRate;
    const double rawDb = rmsDb (in);
    std::printf ("raw vocal RMS %.2f dBFS (%d ch, %.0f Hz, %.2f s)\n",
                 rawDb, in.getNumChannels(), sr, in.getNumSamples() / sr);

    // Raw A-side: the input, stereo-ised exactly as the processor sees it.
    {
        juce::AudioBuffer<float> raw (2, in.getNumSamples());
        raw.copyFrom (0, 0, in, 0, 0, in.getNumSamples());
        if (in.getNumChannels() > 1) raw.copyFrom (1, 0, in, 1, 0, in.getNumSamples());
        else raw.copyFrom (1, 0, in, 0, 0, in.getNumSamples());
        juce::File out (prefix + "--raw.wav");
        bool ok = writeWav (raw, sr, out);
        std::printf ("raw -> %s\n", ok ? out.getFullPathName().toRawUTF8() : "FAILED");
        if (! ok) return 1;
    }

    // Pass 1: defaults, measure the delta the tape path makes.
    double trimDb = 0.0;
    {
        NuReelProcessor proc;
        proc.setPlayConfigDetails (2, 2, sr, 512);
        proc.prepareToPlay (sr, 512);
        auto outBuf = renderThrough (proc, in);
        double d = rmsDb (outBuf);
        trimDb = rawDb - d;
        std::printf ("pass 1 (defaults, OUTPUT 0.0 dB): RMS %.2f dBFS, delta vs raw %+.2f dB -> level-match trim %+.2f dB\n",
                     d, d - rawDb, trimDb);
    }

    // Pass 2: defaults + OUTPUT trimmed by the measured delta (clamped to
    // the knob's range), verify the match.
    {
        NuReelProcessor proc;
        proc.setPlayConfigDetails (2, 2, sr, 512);
        proc.prepareToPlay (sr, 512);
        proc.outputParam->store ((float) juce::jlimit (-12.0, 12.0, trimDb));
        auto outBuf = renderThrough (proc, in);
        double d = rmsDb (outBuf);
        double delta = d - rawDb;
        juce::File out (prefix + "--default-level-matched.wav");
        bool ok = writeWav (outBuf, sr, out);
        std::printf ("pass 2 (defaults, OUTPUT %+.1f dB): RMS %.2f dBFS, delta vs raw %+.2f dB -> %s\n",
                     juce::jlimit (-12.0, 12.0, trimDb), d, delta,
                     (ok && std::abs (delta) <= 0.5) ? "LEVEL MATCHED (within 0.5 dB)" : "FAILED");
        if (! ok || std::abs (delta) > 0.5) return 1;
        std::printf ("processed -> %s\n", out.getFullPathName().toRawUTF8());
    }
    return 0;
}
