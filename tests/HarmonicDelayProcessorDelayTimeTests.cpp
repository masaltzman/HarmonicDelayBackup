#include "../source/processor/HarmonicDelayProcessor.h"
#include "../source/params/Params.h"
#include "HarmonicDelayTestUtils.h" // For waitForDelayTimeRamp

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <iostream>
#include <cmath>

TEST_CASE ("HarmonicDelayProcessor - Delay Time Calculations", "[processor]")
{
    HarmonicDelayProcessor processor;
    auto& apvts = processor.getAPVTS();

    // Initialize processor with a sample rate for the waitForDelayTimeRamp function
    processor.prepareToPlay (44100.0, 512);

    SECTION ("Time Mode Calculations")
    {
        // Set to time mode (not beat divisions) using normalized value (0 = false)
        apvts.getParameter (Params::timeModeID)->setValueNotifyingHost (0.0f);

        // Test various base time values - convert to normalized values
        float baseTimeNormalized = apvts.getParameter (Params::baseTimeID)->convertTo0to1 (0.2f);
        apvts.getParameter (Params::baseTimeID)->setValueNotifyingHost (baseTimeNormalized);

        // Wait for delay time to ramp to target
        waitForDelayTimeRamp (processor, 0.2f);
        REQUIRE (processor.calculateDelayTimeSeconds() == Catch::Approx (0.2f).margin (0.05f));

        baseTimeNormalized = apvts.getParameter (Params::baseTimeID)->convertTo0to1 (0.5f);
        apvts.getParameter (Params::baseTimeID)->setValueNotifyingHost (baseTimeNormalized);

        waitForDelayTimeRamp (processor, 0.5f);
        REQUIRE (processor.calculateDelayTimeSeconds() == Catch::Approx (0.5f).margin (0.05f));

        baseTimeNormalized = apvts.getParameter (Params::baseTimeID)->convertTo0to1 (1.0f);
        apvts.getParameter (Params::baseTimeID)->setValueNotifyingHost (baseTimeNormalized);

        waitForDelayTimeRamp (processor, 1.0f);
        REQUIRE (processor.calculateDelayTimeSeconds() == Catch::Approx (1.0f).margin (0.05f));
    }

    SECTION ("Pitch Offset Calculations")
    {
        // Set base time to 400ms (using normalized value)
        float baseTimeNormalized = apvts.getParameter (Params::baseTimeID)->convertTo0to1 (0.4f);
        apvts.getParameter (Params::baseTimeID)->setValueNotifyingHost (baseTimeNormalized);

        waitForDelayTimeRamp (processor, 0.4f);

        // Test with no pitch offset (middle/0)
        auto* pitchOffsetParam = apvts.getParameter (Params::pitchOffsetID);
        float zeroSemitonesNormalized = pitchOffsetParam->convertTo0to1 (0);
        pitchOffsetParam->setValueNotifyingHost (zeroSemitonesNormalized);

        // Process a few blocks to let the pitch offset apply
        juce::AudioBuffer<float> buffer (2, 512);
        juce::MidiBuffer midiBuffer;
        for (int i = 0; i < 5; ++i)
        {
            buffer.clear();
            processor.processBlock (buffer, midiBuffer);
        }

        float baseTime = processor.calculateDelayTimeSeconds();
        float modifiedTime = processor.calculatePitchModifiedDelay (baseTime);
        REQUIRE (modifiedTime == Catch::Approx (baseTime).margin (0.01f));

        // Test with -3 semitones (should lengthen the delay)
        float minus3SemitonesNormalized = pitchOffsetParam->convertTo0to1 (-3);
        pitchOffsetParam->setValueNotifyingHost (minus3SemitonesNormalized);

        // Process blocks to apply the pitch offset
        for (int i = 0; i < 5; ++i)
        {
            buffer.clear();
            processor.processBlock (buffer, midiBuffer);
        }

        baseTime = processor.calculateDelayTimeSeconds();
        modifiedTime = processor.calculatePitchModifiedDelay (baseTime);
        REQUIRE (modifiedTime == Catch::Approx (baseTime * std::pow (2.0f, 3.0f / 12.0f)).margin (0.01f));

        // Test with +4 semitones (should shorten the delay)
        float plus4SemitonesNormalized = pitchOffsetParam->convertTo0to1 (4);
        pitchOffsetParam->setValueNotifyingHost (plus4SemitonesNormalized);

        // Process blocks to apply the pitch offset
        for (int i = 0; i < 5; ++i)
        {
            buffer.clear();
            processor.processBlock (buffer, midiBuffer);
        }

        baseTime = processor.calculateDelayTimeSeconds();
        modifiedTime = processor.calculatePitchModifiedDelay (baseTime);
        REQUIRE (modifiedTime == Catch::Approx (baseTime * std::pow (2.0f, -4.0f / 12.0f)).margin (0.01f));
    }

    SECTION ("Delay Time Clamping")
    {
        auto* baseTimeParam = apvts.getParameter (Params::baseTimeID);
        auto* pitchOffsetParam = apvts.getParameter (Params::pitchOffsetID);

        // Create buffer for processing
        juce::AudioBuffer<float> buffer (2, 512);
        juce::MidiBuffer midiBuffer;

        // Set base time to minimum
        float minTimeNormalized = baseTimeParam->convertTo0to1 (Params::minDelaySeconds); // 10ms
        baseTimeParam->setValueNotifyingHost (minTimeNormalized);

        // Wait for the base time to ramp
        waitForDelayTimeRamp (processor, Params::minDelaySeconds);

        // Adding negative pitch offset should not go below minimum
        float min12SemitonesNormalized = pitchOffsetParam->convertTo0to1 (-12);
        pitchOffsetParam->setValueNotifyingHost (min12SemitonesNormalized);

        // Process blocks to apply the pitch offset
        for (int i = 0; i < 5; ++i)
        {
            buffer.clear();
            processor.processBlock (buffer, midiBuffer);
        }

        float baseTime = processor.calculateDelayTimeSeconds();
        float modifiedTime = processor.calculatePitchModifiedDelay (baseTime);
        REQUIRE (modifiedTime >= 0.01f); // 10ms minimum

        // Set base time to maximum
        float maxTimeNormalized = baseTimeParam->convertTo0to1 (Params::maxDelaySeconds); // 8s
        baseTimeParam->setValueNotifyingHost (maxTimeNormalized);

        // Wait for the base time to ramp
        waitForDelayTimeRamp (processor, Params::maxDelaySeconds);

        // Adding positive pitch offset should not go above maximum
        float plus12SemitonesNormalized = pitchOffsetParam->convertTo0to1 (12);
        pitchOffsetParam->setValueNotifyingHost (plus12SemitonesNormalized);

        // Process blocks to apply the pitch offset
        for (int i = 0; i < 5; ++i)
        {
            buffer.clear();
            processor.processBlock (buffer, midiBuffer);
        }

        baseTime = processor.calculateDelayTimeSeconds();
        modifiedTime = processor.calculatePitchModifiedDelay (baseTime);
        REQUIRE (modifiedTime <= 8.0f); // 8s maximum
    }

    // Clean up
    processor.releaseResources();
} 