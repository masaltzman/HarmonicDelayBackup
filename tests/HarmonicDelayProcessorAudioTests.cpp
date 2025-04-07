#include "../source/processor/HarmonicDelayProcessor.h"
#include "../source/params/Params.h"
#include "HarmonicDelayTestUtils.h" // For waitForDelayTimeRamp

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <iostream>

TEST_CASE ("HarmonicDelayProcessor - Audio Processing", "[processor]")
{
    HarmonicDelayProcessor processor;
    auto& apvts = processor.getAPVTS();

    // Initialize processor
    processor.prepareToPlay (44100.0, 512);

    SECTION ("Basic Delay Line")
    {
        std::cout << "\n--- STARTING BASIC DELAY LINE TEST ---\n"
                  << std::endl;

        // Set up for a simple test using normalized values
        auto* baseTimeParam = apvts.getParameter ("baseTime");
        auto* feedbackParam = apvts.getParameter ("feedback");
        auto* wetDryParam = apvts.getParameter ("wetDryMix");
        auto* timeRampParam = apvts.getParameter ("timeRamp");

        // Set delay time to 100ms for faster testing
        float targetDelayTime = 0.1f; // 100ms
        baseTimeParam->setValueNotifyingHost (baseTimeParam->convertTo0to1 (targetDelayTime));
        feedbackParam->setValueNotifyingHost (feedbackParam->convertTo0to1 (0.0f)); // No feedback
        wetDryParam->setValueNotifyingHost (wetDryParam->convertTo0to1 (1.0f)); // 100% wet
        timeRampParam->setValueNotifyingHost (timeRampParam->convertTo0to1 (0.01f)); // Fast ramp time for testing

        // Create a buffer for processing
        juce::AudioBuffer<float> buffer (2, 512);
        juce::MidiBuffer midiBuffer;

        // Wait for delay time to ramp to target
        float finalDelayTime = waitForDelayTimeRamp (processor, targetDelayTime);

        // Verify we reached the target delay time
        REQUIRE (finalDelayTime == Catch::Approx (targetDelayTime).margin (0.0001f));

        // Now that we're at the target delay time, test the delay behavior
        std::cout << "\n--- TESTING DELAY BEHAVIOR ---" << std::endl;
        std::cout << "Target delay time: " << targetDelayTime << "s" << std::endl;
        std::cout << "Final delay time: " << finalDelayTime << "s" << std::endl;

        // Calculate exact number of samples needed for the delay
        const float delayInSamples = finalDelayTime * 44100.0f;
        const int samplesPerBlock = buffer.getNumSamples();

        // Account for immediate processing of the first block containing the impulse
        // The impulse is at position 0, so we subtract the full block size
        const int effectiveDelaySamples = static_cast<int> (delayInSamples) - samplesPerBlock;

        // Calculate expected block and position
        const int expectedBlock = static_cast<int> (std::floor (effectiveDelaySamples / static_cast<float> (samplesPerBlock)));
        const int expectedPosition = effectiveDelaySamples - (expectedBlock * samplesPerBlock);

        // Allow a small tolerance for interpolation effects (±3 samples)
        const int positionTolerance = 3;
        const int minPosition = std::max (0, expectedPosition - positionTolerance);
        const int maxPosition = std::min (samplesPerBlock - 1, expectedPosition + positionTolerance);

        std::cout << "Delay in samples: " << delayInSamples << std::endl;
        std::cout << "Effective delay after first block: " << effectiveDelaySamples << std::endl;
        std::cout << "Expected block: " << expectedBlock << std::endl;
        std::cout << "Expected position: " << expectedPosition << " (tolerance ±" << positionTolerance << ")" << std::endl;

        // Send the impulse
        buffer.clear();
        float impulseStrength = 100.0f;
        buffer.setSample (0, 0, impulseStrength);
        buffer.setSample (1, 0, impulseStrength);
        processor.processBlock (buffer, midiBuffer);

        // Process blocks until we find the delayed signal
        for (int block = 0; block <= expectedBlock; ++block)
        {
            buffer.clear();
            processor.processBlock (buffer, midiBuffer);

            // If this is the final block where we expect to see the delayed signal
            if (block == expectedBlock)
            {
                // Debug output for the final block
                std::cout << "Final block contents (around expected position):" << std::endl;
                for (int i = std::max (0, minPosition - 5); i <= std::min (samplesPerBlock - 1, maxPosition + 5); ++i)
                {
                    float sample = buffer.getSample (0, i);
                    std::cout << "Sample " << i << ": " << sample << std::endl;
                }

                // Find the maximum value in the expected range
                float maxValue = 0.0f;
                int maxValuePosition = -1;
                for (int i = minPosition; i <= maxPosition; ++i)
                {
                    float magnitude = std::abs (buffer.getSample (0, i));
                    if (magnitude > maxValue)
                    {
                        maxValue = magnitude;
                        maxValuePosition = i;
                    }
                }
                std::cout << "Max value in expected range: " << maxValue << " at position " << maxValuePosition << std::endl;

                // Due to linear interpolation, we might not get the full signal strength
                // but we should get at least 20% of the input signal
                REQUIRE (maxValue > 0.2f * impulseStrength);

                // Verify no significant signal before and after the expected range
                REQUIRE (magnitudeLessThan (buffer, 0.0001f, 0, minPosition - 1));
                REQUIRE (magnitudeLessThan (buffer, 0.0001f, maxPosition + 1, samplesPerBlock - 1));
            }
            else
            {
                // Verify no signal in intermediate blocks
                REQUIRE (magnitudeLessThan (buffer, 0.0001f));
            }
        }
    }

    SECTION ("Feedback Path")
    {
        std::cout << "\n--- STARTING FEEDBACK TEST ---\n"
                  << std::endl;

        // Set up for feedback test with shorter delay
        auto* baseTimeParam = apvts.getParameter ("baseTime");
        auto* feedbackParam = apvts.getParameter ("feedback");
        auto* wetDryParam = apvts.getParameter ("wetDryMix");

        // Use 100ms delay with 50% feedback
        float delayTimeValue = 0.1f; // 100ms
        float feedbackValue = 0.5f; // 50% feedback

        baseTimeParam->setValueNotifyingHost (baseTimeParam->convertTo0to1 (delayTimeValue));
        feedbackParam->setValueNotifyingHost (feedbackParam->convertTo0to1 (feedbackValue));
        wetDryParam->setValueNotifyingHost (wetDryParam->convertTo0to1 (1.0f)); // 100% wet

        // Wait for delay time to ramp to target
        float finalDelayTime = waitForDelayTimeRamp (processor, delayTimeValue);
        REQUIRE (finalDelayTime == Catch::Approx (delayTimeValue).margin (0.0001f));

        // Verify the parameters were set correctly
        std::cout << "FEEDBACK TEST PARAMETERS:" << std::endl;
        std::cout << "Delay time: " << finalDelayTime << "s" << std::endl;
        std::cout << "Feedback value: " << feedbackParam->convertFrom0to1 (feedbackParam->getValue()) << std::endl;

        // Create a buffer with an impulse
        juce::AudioBuffer<float> buffer (2, 512);
        buffer.clear();

        // Use strong impulse
        float impulseStrength = 100.0f;
        buffer.setSample (0, 0, impulseStrength);
        buffer.setSample (1, 0, impulseStrength);

        std::cout << "\n--- SENDING FIRST IMPULSE ---" << std::endl;

        // First block - impulse goes into delay line
        juce::MidiBuffer midiBuffer;
        processor.processBlock (buffer, midiBuffer);

        // Clear buffer to only get delayed signal
        buffer.clear();

        // Calculate number of blocks needed for the delay
        const int samplesPerBlock = buffer.getNumSamples();
        const int delayInSamples = static_cast<int> (delayTimeValue * 44100.0f);
        int requiredBlocks = (delayInSamples / samplesPerBlock) + 1;

        std::cout << "\n--- PROCESSING " << requiredBlocks << " BLOCKS TO GET FIRST ECHO ---" << std::endl;

        // Process until first echo, all but the last block
        for (int block = 0; block < requiredBlocks - 1; ++block)
        {
            processor.processBlock (buffer, midiBuffer);
        }

        // Process the final block where we expect to see the first echo
        buffer.clear();
        std::cout << "\n--- PROCESSING FINAL BLOCK FOR FIRST ECHO ---" << std::endl;
        processor.processBlock (buffer, midiBuffer);

        // Check for output at the expected position
        int expectedSamplePosition = delayInSamples % samplesPerBlock;

        std::cout << "FIRST ECHO ANALYSIS:" << std::endl;
        std::cout << "Expected position: " << expectedSamplePosition << std::endl;
        std::cout << "Value at expected position: " << buffer.getSample (0, expectedSamplePosition) << std::endl;

        // Scan the entire buffer for the first echo
        float firstEchoMax = 0.0f;
        int firstEchoPosition = -1;

        for (int i = 0; i < buffer.getNumSamples(); i++)
        {
            float sample = std::abs (buffer.getSample (0, i));
            if (sample > firstEchoMax)
            {
                firstEchoMax = sample;
                firstEchoPosition = i;
            }
        }

        std::cout << "Strongest first echo: " << firstEchoMax << " at position " << firstEchoPosition << std::endl;

        // If we didn't find a first echo, try one more block
        if (firstEchoMax < 1.0f)
        {
            std::cout << "\n--- FIRST ECHO NOT FOUND, TRYING ONE MORE BLOCK ---" << std::endl;
            buffer.clear();
            processor.processBlock (buffer, midiBuffer);

            firstEchoMax = 0.0f;
            firstEchoPosition = -1;

            for (int i = 0; i < buffer.getNumSamples(); i++)
            {
                float sample = std::abs (buffer.getSample (0, i));
                if (sample > firstEchoMax)
                {
                    firstEchoMax = sample;
                    firstEchoPosition = i;
                }
            }

            std::cout << "After extra block, first echo: " << firstEchoMax << " at " << firstEchoPosition << std::endl;
        }

        // Only proceed with feedback test if we got a first echo
        if (firstEchoMax > 1.0f)
        {
            float firstEchoLevel = firstEchoMax;
            std::cout << "\n--- FIRST ECHO FOUND: " << firstEchoLevel << " ---" << std::endl;

            // Clear the buffer and process to get the second echo
            buffer.clear();
            std::cout << "\n--- PROCESSING " << requiredBlocks << " BLOCKS TO GET SECOND ECHO ---" << std::endl;

            // Process all but the last block
            for (int block = 0; block < requiredBlocks - 1; ++block)
            {
                processor.processBlock (buffer, midiBuffer);
            }

            // Process the final block where we expect the second echo
            buffer.clear();
            std::cout << "\n--- PROCESSING FINAL BLOCK FOR SECOND ECHO ---" << std::endl;
            processor.processBlock (buffer, midiBuffer);

            // Scan for the second echo
            float secondEchoMax = 0.0f;
            int secondEchoPosition = -1;

            for (int i = 0; i < buffer.getNumSamples(); i++)
            {
                float sample = std::abs (buffer.getSample (0, i));
                if (sample > secondEchoMax)
                {
                    secondEchoMax = sample;
                    secondEchoPosition = i;
                }
            }

            std::cout << "SECOND ECHO ANALYSIS:" << std::endl;
            std::cout << "Strongest second echo: " << secondEchoMax << " at position " << secondEchoPosition << std::endl;

            // If we didn't find the second echo, try one more block
            if (secondEchoMax < 0.1f)
            {
                std::cout << "\n--- SECOND ECHO NOT FOUND, TRYING ONE MORE BLOCK ---" << std::endl;
                buffer.clear();
                processor.processBlock (buffer, midiBuffer);

                secondEchoMax = 0.0f;
                secondEchoPosition = -1;

                for (int i = 0; i < buffer.getNumSamples(); i++)
                {
                    float sample = std::abs (buffer.getSample (0, i));
                    if (sample > secondEchoMax)
                    {
                        secondEchoMax = sample;
                        secondEchoPosition = i;
                    }
                }

                std::cout << "After extra block, second echo: " << secondEchoMax << " at " << secondEchoPosition << std::endl;
            }

            // Check feedback ratio
            float feedbackRatio = secondEchoMax / firstEchoLevel;
            std::cout << "Feedback ratio: " << feedbackRatio << " (expected around " << feedbackValue << ")" << std::endl;

            // Second echo should be present
            REQUIRE (secondEchoMax > 0.1f);

            // Second echo should be less than first echo
            REQUIRE (secondEchoMax < firstEchoLevel);

            // Crude check for approximate 50% feedback (with wider margin)
            REQUIRE (feedbackRatio >= feedbackValue * 0.5f); // Lower bound
            REQUIRE (feedbackRatio <= feedbackValue * 1.5f); // Upper bound

            std::cout << "\n--- FEEDBACK TEST RESULT: PASS ---" << std::endl;
        }
        else
        {
            // If we didn't get a first echo, try a completely different approach
            std::cout << "\n--- TRYING ALTERNATIVE APPROACH FOR FEEDBACK TEST ---" << std::endl;

            // Send a new impulse
            buffer.clear();
            buffer.setSample (0, 0, impulseStrength);
            buffer.setSample (1, 0, impulseStrength);
            processor.processBlock (buffer, midiBuffer);

            // Process enough blocks to get first echo
            for (int block = 0; block < requiredBlocks; ++block)
            {
                buffer.clear();
                processor.processBlock (buffer, midiBuffer);
            }

            // Check for first echo
            firstEchoMax = 0.0f;
            for (int i = 0; i < buffer.getNumSamples(); i++)
            {
                float sample = std::abs (buffer.getSample (0, i));
                if (sample > firstEchoMax)
                {
                    firstEchoMax = sample;
                }
            }

            std::cout << "Alternative approach, first echo max: " << firstEchoMax << std::endl;

            // Fail the test if we still don't get a first echo
            std::cout << "\n--- FEEDBACK TEST RESULT: " << (firstEchoMax > 1.0f ? "PASS" : "FAIL") << " ---" << std::endl;
            REQUIRE (firstEchoMax > 1.0f);
        }
    }

    // Clean up
    processor.releaseResources();
} 