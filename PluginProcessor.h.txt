#pragma once

#include <array>
#include <algorithm>
#include <cmath>
#include <cstddef>

// Self-contained, allocation-free DSP; kept in this header so a normal
// Projucer project only needs the usual four source files.
namespace horizon
{
class Dsp
{
public:
    static constexpr int latency = 288;
    static constexpr double pi = 3.1415926535897932384626433832795;
    static constexpr double drive = 3.9810717055349722; // +12 dB

    void prepare (double sampleRate) noexcept
    {
        const double fc = std::min (1000.0 / std::max (sampleRate, 1.0), 0.45);
        double sum = 0.0;
        for (int i = 0; i < 257; ++i)
        {
            const int n = i - 128;
            const double w = blackman (i, 256);
            const double p = n == 0 ? 2.0 * fc : std::sin (2.0 * pi * fc * n) / (pi * n);
            hp[static_cast<std::size_t> (i)] = p * w;
            sum += p * w;
        }
        for (auto& p : hp)
            p = -p / std::max (sum, 1.0e-9);
        hp[128] += 1.0;

        sum = 0.0;
        constexpr double osFc = 0.1175;
        for (int i = 0; i < 129; ++i)
        {
            const int n = i - 64;
            const double p = n == 0 ? 2.0 * osFc
                                    : std::sin (2.0 * pi * osFc * n) / (pi * n);
            os[static_cast<std::size_t> (i)] = p * blackman (i, 128);
            sum += os[static_cast<std::size_t> (i)];
        }
        for (auto& p : os)
            p /= sum;
        reset();
    }

    void reset() noexcept
    {
        channels = {};
    }

    // Returns the unscaled wet contribution and the aligned dry input.
    // Same filters, coefficients, phase and waveshaper as the ReaJS.
    struct Sample { double dry; double wet; };

    Sample process (int channel, double input) noexcept
    {
        auto& c = channels[static_cast<std::size_t> (channel)];

        c.dry[c.dryPos] = input;
        const double dry = c.dry[(c.dryPos - latency) & 511];
        c.dryPos = (c.dryPos + 1) & 511;

        c.pre[c.prePos] = input;
        c.interp[c.inPos] = filterHP (c.pre, c.prePos);
        c.prePos = (c.prePos + 1) & 511;

        double wet = 0.0;
        for (int phase = 0; phase < 4; ++phase)
        {
            double x = 0.0;
            for (int j = phase, k = 0; j < 129; j += 4, ++k)
                x += 4.0 * os[static_cast<std::size_t> (j)] * c.interp[(c.inPos - k) & 63];

            const double u = std::max (-1.0, std::min (1.0, x * drive));
            c.shaped[c.wetPos] = (0.35 * u + 0.65 * u * u * u) / drive;

            // Phase zero decimation, 64 high-rate samples of delay.
            if (phase == 0)
            {
                wet = os[64] * c.shaped[(c.wetPos - 64) & 255];
                for (int j = 0; j < 64; ++j)
                    wet += os[static_cast<std::size_t> (j)]
                         * (c.shaped[(c.wetPos - j) & 255]
                          + c.shaped[(c.wetPos - 128 + j) & 255]);
            }
            c.wetPos = (c.wetPos + 1) & 255;
        }
        c.inPos = (c.inPos + 1) & 63;

        c.post[c.postPos] = wet;
        wet = filterHP (c.post, c.postPos);
        c.postPos = (c.postPos + 1) & 511;

        return { dry, wet };
    }

private:
    struct Channel
    {
        std::array<double, 512> pre {}, post {}, dry {};
        std::array<double, 64> interp {};
        std::array<double, 256> shaped {};
        int prePos = 0, postPos = 0, dryPos = 0, inPos = 0, wetPos = 0;
    };
    std::array<Channel, 2> channels {};
    std::array<double, 257> hp {};
    std::array<double, 129> os {};

    static double blackman (int i, int last) noexcept
    {
        return 0.42 - 0.5 * std::cos (2.0 * pi * i / last)
                    + 0.08 * std::cos (4.0 * pi * i / last);
    }

    double filterHP (const std::array<double, 512>& b, int pos) const noexcept
    {
        double y = hp[128] * b[(pos - 128) & 511];
        for (int j = 0; j < 128; ++j)
            y += hp[static_cast<std::size_t> (j)]
               * (b[(pos - j) & 511] + b[(pos - 256 + j) & 511]);
        return y;
    }
};
} // namespace horizon

#ifndef HORIZON_DSP_ONLY
#include <JuceHeader.h>
#include <atomic>

class HorizonAudioProcessor final : public juce::AudioProcessor
{
public:
    HorizonAudioProcessor();
    ~HorizonAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int maximumExpectedSamplesPerBlock) override;
    void releaseResources() override {}
    void reset() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlockBypassed (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Horizon"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override
    {
        const double sr = getSampleRate();
        return sr > 0.0 ? 576.0 / sr : 0.0;
    }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorValueTreeState parameters;
    float getAddedPeak() const noexcept { return addedPeak.load (std::memory_order_relaxed); }

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    void process (juce::AudioBuffer<float>&, bool bypassed) noexcept;

    horizon::Dsp dsp;
    std::atomic<float>* excitation = nullptr;
    std::atomic<float> addedPeak { 0.0f };
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothedAmount;
    double meterDecay = 0.9999;
    float meterState = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HorizonAudioProcessor)
};
#endif
