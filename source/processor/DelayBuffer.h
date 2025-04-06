#pragma once

#include <juce_dsp/juce_dsp.h>

class DelayBuffer
{
public:
    DelayBuffer() = default;
    
    void prepare(const juce::dsp::ProcessSpec& spec, float maxDelaySeconds)
    {
        delayLine.reset();
        delayLine.prepare(spec);
        delayLine.setMaximumDelayInSamples(static_cast<int>(maxDelaySeconds * spec.sampleRate));
    }
    
    void pushSample(int channel, float sample)
    {
        if (channel < 2) // Stereo only for now
            delayLine.pushSample(channel, sample);
    }
    
    float popSample(int channel, float delayInSamples)
    {
        if (channel < 2) // Stereo only for now
            return delayLine.popSample(channel, delayInSamples);
        return 0.0f;
    }
    
    void reset()
    {
        delayLine.reset();
    }

private:
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::Linear> delayLine { 1 }; // Start with minimal size
}; 