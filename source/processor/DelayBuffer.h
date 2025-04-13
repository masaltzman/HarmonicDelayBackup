#pragma once

#include <juce_dsp/juce_dsp.h>
#include <iostream>

class DelayBuffer
{
public:
    DelayBuffer() = default;
    
    void prepare(const juce::dsp::ProcessSpec& spec, float maxDelaySeconds)
    {
        // Ensure we have a reasonable maximum delay time
        int maxDelaySamples = static_cast<int>(maxDelaySeconds * spec.sampleRate);
        maxDelaySamples = std::max(maxDelaySamples, 44100); // Always allocate at least 1s of delay
        
        std::cout << "Preparing DelayBuffer with " << maxDelaySamples 
                  << " samples max delay at " << spec.sampleRate << " Hz" << std::endl;
        
        // Store current spec for debugging
        currentSampleRate = spec.sampleRate;
        currentMaxDelay = maxDelaySamples;
        
        // Reset and prepare the delay line
        delayLine.reset();
        delayLine.prepare(spec);
        delayLine.setMaximumDelayInSamples(maxDelaySamples);
        
        // Initialize the buffer with silence - CRITICAL
        // Fill the entire buffer with zeros so we have valid samples to read
        for (int ch = 0; ch < static_cast<int> (spec.numChannels); ++ch)
        {
            for (int i = 0; i < maxDelaySamples; ++i)
            {
                delayLine.pushSample(ch, 0.0f);
            }
        }
        
        std::cout << "DelayBuffer initialized with " << spec.numChannels 
                  << " channels, filled with " << maxDelaySamples << " zeros each" << std::endl;
        
        // Test reading from the buffer to make sure initialization worked
        float testSample = popSample(0, maxDelaySamples * 0.5f);
        std::cout << "Test read after initialization: " << testSample << std::endl;
        
        // Enable more verbose debugging during development
        debugCounter = 0;
        debugEvery = 1000;  // Log every 100 operations
        enableExtraDebug = false;
    }
    
    void pushSample(int channel, float sample)
    {
        if (channel < 2) // Stereo only for now
        {
            // Debug output for strong signals or periodically
            // if (std::abs(sample) > 1.0f || 
            //     (enableExtraDebug && (++debugCounter % debugEvery == 0)))
            // {
            //     std::cout << "Push: ch=" << channel 
            //               << ", val=" << sample 
            //               << ", counter=" << pushCounter
            //               << std::endl;
            // }
            
            pushCounter++;
            delayLine.pushSample(channel, sample);
        }
    }
    
    float popSample(int channel, float delayInSamples)
    {
        if (channel < 2) // Stereo only for now
        {
            // Ensure valid delay time that doesn't exceed the buffer
            delayInSamples = std::min(delayInSamples, static_cast<float>(currentMaxDelay - 1));
            delayInSamples = std::max(1.0f, delayInSamples);
            
            float sample = delayLine.popSample(channel, delayInSamples);
            
            // Debug output for strong signals or periodically
            if (std::abs(sample) > 1.0f || 
                (enableExtraDebug && (debugCounter % debugEvery == 0)))
            {
                std::cout << "Pop: ch=" << channel 
                          << ", delay=" << delayInSamples 
                          << ", val=" << sample
                          << ", counter=" << popCounter
                          << std::endl;
            }
            
            popCounter++;
            return sample;
        }
        return 0.0f;
    }
    
    void reset()
    {
        delayLine.reset();
        
        // Re-initialize with silence
        for (int ch = 0; ch < 2; ++ch) // Assuming stereo
        {
            for (int i = 0; i < currentMaxDelay; ++i)
            {
                delayLine.pushSample(ch, 0.0f);
            }
        }
        
        std::cout << "DelayBuffer reset and filled with zeros" << std::endl;
        
        // Reset counters
        pushCounter = 0;
        popCounter = 0;
        debugCounter = 0;
    }
    
    // Return stats for debugging
    std::string getDebugInfo() const
    {
        std::string info = "DelayBuffer: ";
        info += "push=" + std::to_string(pushCounter);
        info += ", pop=" + std::to_string(popCounter);
        info += ", ratio=" + std::to_string(pushCounter > 0 ? 
                                           static_cast<float>(popCounter) / pushCounter : 0.0f);
        return info;
    }

private:
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::Linear> delayLine { 44100 }; // Start with a reasonable size
    double currentSampleRate = 44100.0;
    int currentMaxDelay = 44100;
    
    // Debugging counters
    uint64_t pushCounter = 0;
    uint64_t popCounter = 0;
    uint64_t debugCounter = 0;
    uint64_t debugEvery = 100;
    bool enableExtraDebug = false;
}; 