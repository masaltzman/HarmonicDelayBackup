#include "TapeDelayBuffer.h"
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>

class OversampledTapeDelay
{
public:
    OversampledTapeDelay (int numChannels,
        float maxDelaySeconds,
        size_t oversampleFactor = 4,
        double rampTimeSeconds = 0.005)
        : oversampler_ (static_cast<size_t> (numChannels),
              static_cast<size_t> (getOversamplingExponent (oversampleFactor)),
              juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR),
          // allocate delay buffer for _oversampled_ sample‐rate:
          tape_ (numChannels, maxDelaySeconds, rampTimeSeconds)
    {
        oversampler_.reset();
        DBG ("OversampledTapeDelay constructor, factor: " << oversampleFactor << " " << oversampler_.getOversamplingFactor());
        DBG ("OversampledTapeDelay constructor, maxDelaySeconds: " << maxDelaySeconds << " rampTimeSeconds: " << rampTimeSeconds);
    }

    void prepare (const juce::dsp::ProcessSpec& spec)
    {
        oversampler_.initProcessing ((size_t) spec.maximumBlockSize);
        double osRate = spec.sampleRate * double (oversampler_.getOversamplingFactor());
        tape_.prepare (osRate);
    }

    void processBlock (juce::AudioBuffer<float>& buffer)
    {
        // 1) upsample
        auto block = juce::dsp::AudioBlock<float> (buffer);
        auto osBlock = oversampler_.processSamplesUp (block);

        // 2) run tape delay at oversampled rate
        for (size_t ch = 0; ch < osBlock.getNumChannels(); ++ch)
            for (size_t i = 0; i < osBlock.getNumSamples(); ++i)
            {
                float in = osBlock.getChannelPointer (ch)[i];

                osBlock.getChannelPointer (ch)[i] = tape_.processSample (static_cast<int> (ch), in);
            }

        // 3) downsample
        oversampler_.processSamplesDown (block);
        for (size_t ch = 0; ch < block.getNumChannels(); ++ch)
            for (size_t i = 0; i < block.getNumSamples(); ++i)
            {
                float output = block.getChannelPointer (ch)[i];
                // DBG ("output: " << output);
            }
    }

    void setTargetDelay (float delaySeconds)
    {
        float delaySamplesOS = static_cast<float> (delaySeconds * sampleRateHz_ * static_cast<double> (oversampler_.getOversamplingFactor()));
        tape_.setTargetDelay (delaySamplesOS);
    }

    void setDelayInSamples (float delaySamples)
    {
        tape_.setDelayInSamples (delaySamples);
    }

    void setMix (float mix)
    {
        tape_.setMix (mix);
    }

    void setFeedback (float feedback)
    {
        tape_.setFeedback (feedback);
    }

private:
    constexpr size_t getOversamplingExponent (size_t multiplier)
    {
        if ((multiplier <= 0) || ((multiplier & (multiplier - 1)) != 0))
            throw std::invalid_argument ("Multiplier must be a power of 2!");

        size_t exponent = 0;
        while (multiplier >>= 1)
            ++exponent;

        return exponent;
    }

    double sampleRateHz_ = 48000.0;
    juce::dsp::Oversampling<float> oversampler_;
    TapeDelayBuffer tape_;
};
