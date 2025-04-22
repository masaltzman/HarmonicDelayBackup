#include "../source/processor/HarmonicDelayProcessor.h"
#include "../source/utils/BeatDivisionCalculator.h"
#include "../source/params/Params.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

// TEST_CASE ("BeatDivisionCalculator", "[processor]")
// {
//     HarmonicDelayProcessor processor;
//     auto& apvts = processor.getAPVTS();
//     // Prepare with a known sample rate/block size
//     processor.prepareToPlay (44100.0, 512);
//     // Force beat division mode
//     apvts.getParameter (Params::timeModeID)->setValueNotifyingHost (1.0f);
//     // Set feedback=0 so getTailLengthSeconds() returns pure delay time
//     apvts.getParameter (Params::feedbackID)->setValueNotifyingHost (0.0f);

//     // Create a reusable buffer
//     juce::AudioBuffer<float> buffer (2, 512);
//     juce::MidiBuffer midiBuffer;

//     auto* baseTimeParameter = apvts.getParameter (Params::baseTimeID);

//     SECTION ("Normalized=0.0 -> 4 Bars")
//     {
//         // 4 bars at 120 BPM => 8 seconds
//         // For 4 bars, set baseTime to minimum (0.01s) which maps to 0.0 normalized
//         baseTimeParameter->setValueNotifyingHost (baseTimeParameter->convertTo0to1 (Params::minDelaySeconds));

//         // Directly test the calculation function
//         float calculatedDelay = processor.calculateDelayTimeSeconds({});
//         REQUIRE (calculatedDelay == Catch::Approx (8.0f).margin (0.01f));
//     }

//     SECTION ("Quarter Note (1/4)")
//     {
//         // Quarter note at 120 BPM => 0.5 seconds (2.0s * 0.25)
//         // For 1/4 note (~0.367 normalized), set baseTime to about 3.0 seconds
//         float targetValue = Params::minDelaySeconds + 0.367f * (Params::maxDelaySeconds - Params::minDelaySeconds);
//         baseTimeParameter->setValueNotifyingHost (baseTimeParameter->convertTo0to1 (targetValue));

//         // Directly test the calculation function
//         float calculatedDelay = processor.calculateDelayTimeSeconds({});
//         REQUIRE (calculatedDelay == Catch::Approx (0.5f).margin (0.01f));
//     }

//     SECTION ("Eighth Note Triplet (1/8T)")
//     {
//         // Eighth note triplet at 120 BPM => ~0.167 seconds (2.0s * 0.125 * 2/3)
//         // For 1/8T note (~0.7 normalized), set baseTime to about 5.6 seconds
//         float targetValue = Params::minDelaySeconds + 0.7f * (Params::maxDelaySeconds - Params::minDelaySeconds);
//         baseTimeParameter->setValueNotifyingHost (baseTimeParameter->convertTo0to1 (targetValue));

//         // Directly test the calculation function
//         float calculatedDelay = processor.calculateDelayTimeSeconds({});
//         REQUIRE (calculatedDelay == Catch::Approx (0.167f).margin (0.01f));
//     }

//     SECTION ("Dotted 16th Note (1/16D)")
//     {
//         // Dotted 16th note at 120 BPM => ~0.1875 seconds (2.0s * 0.0625 * 1.5)
//         // For 1/16D note (~0.833 normalized), set baseTime to about 6.7 seconds
//         const size_t numDivisions = BeatDivisionCalculator::getNumDivisions();
//         float normalizedValue = (12.0f + 0.5f) / (float) numDivisions; // ~0.833 - maps to 1/16D
//         float targetValue = Params::minDelaySeconds + normalizedValue * (Params::maxDelaySeconds - Params::minDelaySeconds);

//         // Verify BeatDivisionCalculator mapping (optional sanity check)
//         REQUIRE (BeatDivisionCalculator::getMultiplier (normalizedValue) == Catch::Approx (0.09375f));

//         baseTimeParameter->setValueNotifyingHost (baseTimeParameter->convertTo0to1 (targetValue));

//         // Directly test the calculation function
//         float actualDelay = processor.calculateDelayTimeSeconds({});
//         REQUIRE (actualDelay == Catch::Approx (0.1875f).margin (0.01f)); // Expected: 2.0s * 0.09375f = 0.1875s
//     }

//     SECTION ("Normalized=1.0 -> 1/32")
//     {
//         // 1/32 bar at 120 BPM => 0.0625 seconds
//         // For 1/32 note (1.0 normalized), set baseTime to maximum (8.0s)
//         baseTimeParameter->setValueNotifyingHost (baseTimeParameter->convertTo0to1 (Params::maxDelaySeconds));

//         // Directly test the calculation function
//         float calculatedDelay = processor.calculateDelayTimeSeconds({});
//         REQUIRE (calculatedDelay == Catch::Approx (0.0625f).margin (0.01f));
//     }
// } 