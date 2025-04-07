#pragma once

#include "../source/processor/HarmonicDelayProcessor.h"
#include <iostream>

// Helper function to wait for delay time to ramp to target value
inline float waitForDelayTimeRamp (HarmonicDelayProcessor& processor, float targetDelayTime, float tolerance = 0.0001f, int maxBlocksToWait = 100)
{
    auto& apvts = processor.getAPVTS();
    auto* baseTimeParam = apvts.getParameter ("baseTime");

    // Create a buffer for processing
    juce::AudioBuffer<float> buffer (2, 512);
    juce::MidiBuffer midiBuffer;

    std::cout << "Waiting for delay time to ramp to target value (" << targetDelayTime << "s)..." << std::endl;
    bool reachedTarget = false;
    int blocksProcessed = 0;
    float currentDelayTime = 0.0f;

    while (!reachedTarget && blocksProcessed < maxBlocksToWait)
    {
        buffer.clear();
        processor.processBlock (buffer, midiBuffer);
        blocksProcessed++;

        // Check if we've reached the target delay time
        currentDelayTime = baseTimeParam->convertFrom0to1 (baseTimeParam->getValue());
        if (std::abs (currentDelayTime - targetDelayTime) < tolerance)
        {
            reachedTarget = true;
            std::cout << "Reached target delay time after " << blocksProcessed << " blocks" << std::endl;
        }
    }

    if (!reachedTarget)
    {
        std::cout << "WARNING: Did not reach target delay time after " << maxBlocksToWait
                  << " blocks. Current: " << currentDelayTime << ", Target: " << targetDelayTime << std::endl;
    }

    return currentDelayTime;
}

// Returns true if the absolute value of all samples in the buffer are < magnitude
// If startSample and endSample are provided, only checks that range
inline bool magnitudeLessThan (const juce::AudioBuffer<float>& buffer, float magnitude, int startSample = 0, int endSample = -1)
{
    if (endSample < 0)
        endSample = buffer.getNumSamples() - 1;

    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
    {
        for (int sample = startSample; sample <= endSample; ++sample)
        {
            if (std::abs (buffer.getSample (channel, sample)) >= magnitude)
                return false;
        }
    }
    return true;
}

// Returns true if the absolute value of at least one sample in the given range is > magnitude
inline bool magnitudeGreaterThan (const juce::AudioBuffer<float>& buffer, float magnitude, int startSample, int endSample)
{
    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
    {
        for (int sample = startSample; sample <= endSample; ++sample)
        {
            if (std::abs (buffer.getSample (channel, sample)) > magnitude)
                return true;
        }
    }
    return false;
} 