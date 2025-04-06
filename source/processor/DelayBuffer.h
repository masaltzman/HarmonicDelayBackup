#pragma once

#include <juce_dsp/juce_dsp.h>

class DelayBuffer
{
public:
    DelayBuffer() = default;
    
    void prepare(const juce::dsp::ProcessSpec& spec, float maxDelaySeconds)
    {
        // Ensure we have a reasonable maximum delay time
        int maxDelaySamples = static_cast<int>(maxDelaySeconds * spec.sampleRate);
        maxDelaySamples = std::max(maxDelaySamples, 44100); // Always allocate at least 1s of delay
        
        // Reset and prepare the delay line
        delayLine.reset();
        delayLine.prepare(spec);
        delayLine.setMaximumDelayInSamples(maxDelaySamples);
        
        // Store current spec for debugging
        currentSampleRate = spec.sampleRate;
        currentMaxDelay = maxDelaySamples;
    }
    
    void pushSample(int channel, float sample)
    {
        if (channel < 2) // Stereo only for now
            delayLine.pushSample(channel, sample);
    }
    
    float popSample(int channel, float delayInSamples)
    {
        if (channel < 2) // Stereo only for now
        {
            // Ensure valid delay time that doesn't exceed the buffer
            delayInSamples = std::min(delayInSamples, static_cast<float>(currentMaxDelay - 1));
            delayInSamples = std::max(1.0f, delayInSamples);
            
            return delayLine.popSample(channel, delayInSamples);
        }
        return 0.0f;
    }
    
    void reset()
    {
        delayLine.reset();
    }

private:
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::Linear> delayLine { 44100 }; // Start with a reasonable size
    double currentSampleRate = 44100.0;
    int currentMaxDelay = 44100;
}; 