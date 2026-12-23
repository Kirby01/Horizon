#include "PluginProcessor.h"
#include "PluginEditor.h"

HorizonAudioProcessor::HorizonAudioProcessor()
    : AudioProcessor (BusesProperties()
                         .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                         .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      parameters (*this, nullptr, "HorizonState", createParameterLayout())
{
    excitation = parameters.getRawParameterValue ("excitation");
    setLatencySamples (horizon::Dsp::latency);
}

juce::AudioProcessorValueTreeState::ParameterLayout HorizonAudioProcessor::createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add (std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "excitation", 1 },
        "Excitation",
        juce::NormalisableRange<float> (0.0f, 200.0f, 0.1f),
        30.0f));
    return layout;
}

void HorizonAudioProcessor::prepareToPlay (double sampleRate, int)
{
    dsp.prepare (sampleRate);
    smoothedAmount.reset (sampleRate, 0.015);
    meterDecay = std::exp (-1.0 / (std::max (sampleRate, 1.0) * 0.25));
    reset();
    setLatencySamples (horizon::Dsp::latency);
}

void HorizonAudioProcessor::reset()
{
    dsp.reset();
    smoothedAmount.setCurrentAndTargetValue (0.01f * excitation->load());
    meterState = 0.0f;
    addedPeak.store (0.0f, std::memory_order_relaxed);
}

bool HorizonAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto input = layouts.getMainInputChannelSet();
    const auto output = layouts.getMainOutputChannelSet();
    return input == output && (output == juce::AudioChannelSet::mono()
                            || output == juce::AudioChannelSet::stereo());
}

void HorizonAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer,
                                          juce::MidiBuffer& midi)
{
    midi.clear();
    process (buffer, false);
}

void HorizonAudioProcessor::processBlockBypassed (juce::AudioBuffer<float>& buffer,
                                                  juce::MidiBuffer& midi)
{
    midi.clear();
    process (buffer, true);
}

void HorizonAudioProcessor::process (juce::AudioBuffer<float>& buffer, bool bypassed) noexcept
{
    juce::ScopedNoDenormals noDenormals;
    const int channels = juce::jmin (2, getTotalNumInputChannels(), buffer.getNumChannels());
    const int samples = buffer.getNumSamples();
    for (int ch = channels; ch < buffer.getNumChannels(); ++ch)
        buffer.clear (ch, 0, samples);

    smoothedAmount.setTargetValue (0.01f * excitation->load (std::memory_order_relaxed));

    auto* left = channels > 0 ? buffer.getWritePointer (0) : nullptr;
    auto* right = channels > 1 ? buffer.getWritePointer (1) : nullptr;

    for (int i = 0; i < samples; ++i)
    {
        const float amount = smoothedAmount.getNextValue();
        float peak = 0.0f;
        for (int ch = 0; ch < channels; ++ch)
        {
            auto* data = ch == 0 ? left : right;
            const double x = static_cast<double> (data[i]);
            const auto s = dsp.process (ch, std::isfinite (x) ? x : 0.0);
            const double added = bypassed ? 0.0 : amount * s.wet;
            data[i] = static_cast<float> (s.dry + added);
            peak = std::max (peak, static_cast<float> (std::abs (added)));
        }
        meterState = std::max (peak, static_cast<float> (meterState * meterDecay));
    }
    addedPeak.store (meterState, std::memory_order_relaxed);
}

juce::AudioProcessorEditor* HorizonAudioProcessor::createEditor()
{
    return new HorizonAudioProcessorEditor (*this);
}

void HorizonAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = parameters.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void HorizonAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (parameters.state.getType()))
            parameters.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new HorizonAudioProcessor();
}
