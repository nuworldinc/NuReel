#include "PluginProcessor.h"
#include "PluginEditor.h"

//==============================================================================
juce::AudioProcessorValueTreeState::ParameterLayout NuReelProcessor::createParameterLayout()
{
    using P = juce::AudioParameterFloat;
    using C = juce::AudioParameterChoice;
    using B = juce::AudioParameterBool;
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    // Face-language value text lives on the parameters themselves (the
    // APVTS slider attachment overrides any slider-level text function):
    // DRIVE shows "+4.2", TONE shows "Warm", WOW shows "- OFF" at minimum,
    // HISS shows "- LOW" at the default, OUTPUT shows "0.0 dB".
    auto driveText = [] (float v, int) { return (v >= 0 ? "+" : "") + juce::String (v, 1); };
    auto toneText = [] (float v, int) {
        if (v <= -34.0f) return juce::String ("Deep Warm");
        if (v <= -8.0f)  return juce::String ("Warm");
        if (v <= 8.0f)   return juce::String ("Neutral");
        if (v <= 34.0f)  return juce::String ("Bright");
        return juce::String ("Very Bright");
    };
    auto wowText = [] (float v, int) {
        return v < 0.05f ? juce::String ("- OFF") : juce::String (juce::roundToInt (v));
    };
    auto hissText = [] (float v, int) {
        if (v < 0.05f)  return juce::String ("OFF");
        if (v <= 33.0f) return juce::String ("- LOW");
        if (v <= 66.0f) return juce::String ("MED");
        return juce::String ("HIGH");
    };
    auto outputText = [] (float v, int) { return juce::String (v, 1) + " dB"; };

    params.push_back (std::make_unique<P> ("drive", "Drive",
        juce::NormalisableRange<float> (-6.0f, 12.0f, 0.1f), 4.2f,
        juce::AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction (driveText)));
    params.push_back (std::make_unique<P> ("tone", "Tone",
        juce::NormalisableRange<float> (-50.0f, 50.0f, 1.0f), -20.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction (toneText)));
    params.push_back (std::make_unique<P> ("wow", "Wow / Flutter",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel ("%").withStringFromValueFunction (wowText)));
    params.push_back (std::make_unique<P> ("hiss", "Hiss",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 15.0f,
        juce::AudioParameterFloatAttributes().withLabel ("%").withStringFromValueFunction (hissText)));
    params.push_back (std::make_unique<P> ("output", "Output",
        juce::NormalisableRange<float> (-12.0f, 12.0f, 0.1f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction (outputText)));
    params.push_back (std::make_unique<C> ("speed", "Speed",
        juce::StringArray { "15 ips", "30 ips" }, TapeEngine::Ips15));
    params.push_back (std::make_unique<C> ("character", "Tape Character",
        juce::StringArray { "Classic", "Rich", "Grit" }, TapeEngine::Classic));
    params.push_back (std::make_unique<C> ("texture", "Texture",
        juce::StringArray { "Smooth", "Grain", "Worn" }, TapeEngine::Smooth));
    params.push_back (std::make_unique<B> ("bypass", "Bypass", false));
    return { params.begin(), params.end() };
}

NuReelProcessor::NuReelProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      parameters (*this, nullptr, "NuReelParams", createParameterLayout())
{
    driveParam     = parameters.getRawParameterValue ("drive");
    toneParam      = parameters.getRawParameterValue ("tone");
    wowParam       = parameters.getRawParameterValue ("wow");
    hissParam      = parameters.getRawParameterValue ("hiss");
    outputParam    = parameters.getRawParameterValue ("output");
    speedParam     = parameters.getRawParameterValue ("speed");
    characterParam = parameters.getRawParameterValue ("character");
    textureParam   = parameters.getRawParameterValue ("texture");
    bypassParam    = parameters.getRawParameterValue ("bypass");
}

bool NuReelProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in  = layouts.getMainInputChannelSet();
    const auto out = layouts.getMainOutputChannelSet();
    return (in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo())
        && out == juce::AudioChannelSet::stereo();
}

void NuReelProcessor::prepareToPlay (double sampleRate, int)
{
    currentSampleRate = sampleRate;
    engine.prepare (sampleRate);
    haveLastSettings = false;
    refreshEngineSettings (true);
}

void NuReelProcessor::refreshEngineSettings (bool force)
{
    TapeEngine::Settings s;
    s.driveDb   = *driveParam;
    s.tone      = *toneParam;
    s.wowPct    = *wowParam;
    s.hissPct   = *hissParam;
    s.outputDb  = *outputParam;
    s.speed     = (int) *speedParam;
    s.character = (int) *characterParam;
    s.texture   = (int) *textureParam;

    if (! force && haveLastSettings
        && s.driveDb == lastSettings.driveDb && s.tone == lastSettings.tone
        && s.wowPct == lastSettings.wowPct && s.hissPct == lastSettings.hissPct
        && s.outputDb == lastSettings.outputDb && s.speed == lastSettings.speed
        && s.character == lastSettings.character && s.texture == lastSettings.texture)
        return;

    engine.setSettings (s);
    lastSettings = s;
    haveLastSettings = true;
}

void NuReelProcessor::updateTransportState (int numSamples)
{
    const int override_ = transportOverride.load();
    if (override_ >= 0)
    {
        transportPlaying.store (override_ == 1);
        if (override_ == 1)
        {
            accumulatedSeconds += numSamples / currentSampleRate;
            transportSeconds.store (accumulatedSeconds);
        }
        return;
    }

    // Standalone: there is no host transport to follow (the standalone
    // wrapper's playhead never reports playing, which is why v1.0.0's
    // PLAY stayed dead there). The editor's PLAY/STOP buttons drive the
    // internal transport flag; while it is on, the counter accumulates
    // from the audio clock exactly as it does for a playing host with no
    // reported position, so reels + counter behave the same.
    if (isStandalone())
    {
        const bool sp = standalonePlaying.load();
        transportPlaying.store (sp);
        transportRecording.store (false);
        if (sp)
        {
            accumulatedSeconds += numSamples / currentSampleRate;
            transportSeconds.store (accumulatedSeconds);
        }
        return;
    }

    bool playing = false, recording = false;
    double seconds = -1.0;

    if (auto* ph = getPlayHead())
    {
        if (auto pos = ph->getPosition())
        {
            playing = pos->getIsPlaying();
            recording = pos->getIsRecording();
            if (auto t = pos->getTimeInSeconds()) seconds = *t;
        }
    }

    transportPlaying.store (playing);
    transportRecording.store (recording);
    if (seconds >= 0.0)
    {
        transportSeconds.store (seconds);
        accumulatedSeconds = seconds;
    }
    else if (playing)
    {
        accumulatedSeconds += numSamples / currentSampleRate;
        transportSeconds.store (accumulatedSeconds);
    }
}

void NuReelProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    refreshEngineSettings (false);
    updateTransportState (buffer.getNumSamples());

    const int numCh = buffer.getNumChannels();
    const int numSamples = buffer.getNumSamples();

    if (*bypassParam > 0.5f)
    {
        // True bypass: samples pass untouched (bench proves bit-exact).
        for (int ch = 0; ch < numCh; ++ch)
        {
            float peak = 0.0f;
            auto* d = buffer.getReadPointer (ch);
            for (int i = 0; i < numSamples; ++i) peak = juce::jmax (peak, std::abs (d[i]));
            peakLevels[(size_t) juce::jmin (1, ch)].store (peak);
        }
        return;
    }

    if (numCh == 1)
    {
        auto* d = buffer.getWritePointer (0);
        float peak = 0.0f;
        for (int i = 0; i < numSamples; ++i)
        {
            float l = d[i], r = d[i];
            engine.processSample (l, r);
            d[i] = 0.5f * (l + r);
            peak = juce::jmax (peak, std::abs (d[i]));
        }
        peakLevels[0].store (peak); peakLevels[1].store (peak);
        return;
    }

    auto* dl = buffer.getWritePointer (0);
    auto* dr = buffer.getWritePointer (1);
    float peakL = 0.0f, peakR = 0.0f;
    for (int i = 0; i < numSamples; ++i)
    {
        float l = dl[i], r = dr[i];
        engine.processSample (l, r);
        dl[i] = l; dr[i] = r;
        peakL = juce::jmax (peakL, std::abs (l));
        peakR = juce::jmax (peakR, std::abs (r));
    }
    peakLevels[0].store (peakL);
    peakLevels[1].store (peakR);
}

juce::AudioProcessorEditor* NuReelProcessor::createEditor()
{
    return new NuReelEditor (*this);
}

void NuReelProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = parameters.copyState();
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    copyXmlToBinary (*xml, destData);
}

void NuReelProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml (getXmlFromBinary (data, sizeInBytes));
    if (xml != nullptr && xml->hasTagName (parameters.state.getType()))
    {
        parameters.replaceState (juce::ValueTree::fromXml (*xml));
        haveLastSettings = false;
        refreshEngineSettings (true);
    }
}

//==============================================================================
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new NuReelProcessor();
}
