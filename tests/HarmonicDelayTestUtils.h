#pragma once

#include "../source/processor/HarmonicDelayProcessor.h"
#include "../source/params/Params.h"
#include <iostream>

// Helper function to wait for delay time to ramp to target value
inline float waitForDelayTimeRamp (HarmonicDelayProcessor& processor, float targetDelayTime, float tolerance = 0.0001f, int maxBlocksToWait = 100)
{    // Create a buffer for processing
    juce::AudioBuffer<float> buffer (2, 512);
    juce::MidiBuffer midiBuffer;

    std::cout << "Waiting for delay time to ramp to target value (" << targetDelayTime << "s)..." << std::endl;
    bool reachedTarget = false;
    int blocksProcessed = 0;
    float currentDelayTime = 0.0f;

    // Process one initial block before starting the check loop
    buffer.clear();
    processor.processBlock (buffer, midiBuffer);
    blocksProcessed++;

    while (!reachedTarget && blocksProcessed < maxBlocksToWait)
    {
        buffer.clear();
        processor.processBlock (buffer, midiBuffer);
        blocksProcessed++;

        // Check if we've reached the target delay time
        currentDelayTime = processor.getSmoothedDelayTime();
        if (std::abs (currentDelayTime - targetDelayTime) < tolerance)
        {
            reachedTarget = true;
            std::cout << "Reached target delay time " << currentDelayTime << " after " << blocksProcessed << " blocks" << std::endl;
        }
    }

    if (!reachedTarget)
    {
        std::cout << "WARNING: Did not reach target delay time after " << maxBlocksToWait
                  << " blocks. Current: " << currentDelayTime << ", Target: " << targetDelayTime << std::endl;
    }

    return currentDelayTime;
}
