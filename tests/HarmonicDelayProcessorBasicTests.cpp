#include "../source/processor/HarmonicDelayProcessor.h"
#include "../source/params/Params.h"
#include "HarmonicDelayTestUtils.h" // For waitForDelayTimeRamp

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <iostream>

TEST_CASE ("HarmonicDelayProcessor - Basic Setup", "[processor]")
{
    HarmonicDelayProcessor processor;
    auto& apvts = processor.getAPVTS();

    SECTION ("Parameter Initialization")
    {
        // We need to check the actual values using the AudioProcessor's parameter interface
        auto* baseTimeParam = apvts.getParameter ("baseTime");
        auto* feedbackParam = apvts.getParameter ("feedback");
        auto* wetDryParam = apvts.getParameter ("wetDryMix");
        auto* timeRampParam = apvts.getParameter ("timeRamp");

        // Check that these values match what we expect using the proper value conversion
        float baseTimeActual = baseTimeParam->convertFrom0to1 (baseTimeParam->getValue());
        float feedbackActual = feedbackParam->convertFrom0to1 (feedbackParam->getValue());
        float wetDryActual = wetDryParam->convertFrom0to1 (wetDryParam->getValue());
        float timeRampActual = timeRampParam->convertFrom0to1 (timeRampParam->getValue());

        std::cout << "Parameter actual values:" << std::endl
                  << "baseTime: " << baseTimeActual << std::endl
                  << "feedback: " << feedbackActual << std::endl
                  << "wetDry: " << wetDryActual << std::endl
                  << "timeRamp: " << timeRampActual << std::endl;

        // Check that they match our expected defaults
        REQUIRE (baseTimeActual == Catch::Approx (0.2f).margin (0.01f));
        REQUIRE (feedbackActual == Catch::Approx (0.0f).margin (0.01f));
        REQUIRE (wetDryActual == Catch::Approx (0.5f).margin (0.01f));
        REQUIRE (timeRampActual == Catch::Approx (0.25f).margin (0.01f));

        // Check parameter ranges
        auto* pitchOffset = dynamic_cast<juce::AudioParameterInt*> (apvts.getParameter ("pitchOffset"));
        REQUIRE (pitchOffset != nullptr);
        REQUIRE (pitchOffset->getRange().getStart() == -12);
        REQUIRE (pitchOffset->getRange().getEnd() == 12);

        auto* feedback = dynamic_cast<juce::AudioParameterFloat*> (apvts.getParameter ("feedback"));
        REQUIRE (feedback != nullptr);
        REQUIRE (feedback->getNormalisableRange().end == 0.95f);
    }

    SECTION ("Delay Buffer Management")
    {
        // Before prepare, buffer should be nullptr
        processor.prepareToPlay (44100.0, 512);

        // After prepare, buffer should be allocated
        processor.releaseResources();
        // After release, buffer should be nullptr again
    }

    SECTION ("Parameter Value Changes")
    {
        // Test setting and getting parameter values
        apvts.getParameter ("baseTime")->setValueNotifyingHost (apvts.getParameter ("baseTime")->convertTo0to1 (0.5f));
        REQUIRE (apvts.getParameter ("baseTime")->convertFrom0to1 (apvts.getParameter ("baseTime")->getValue()) == Catch::Approx (0.5f));

        apvts.getParameter ("feedback")->setValueNotifyingHost (apvts.getParameter ("feedback")->convertTo0to1 (0.5f));
        REQUIRE (apvts.getParameter ("feedback")->convertFrom0to1 (apvts.getParameter ("feedback")->getValue()) == Catch::Approx (0.5f));
    }

    SECTION ("State Save/Load")
    {
        // Set some non-default values using normalized values
        apvts.getParameter ("baseTime")->setValueNotifyingHost (apvts.getParameter ("baseTime")->convertTo0to1 (0.5f));
        apvts.getParameter ("feedback")->setValueNotifyingHost (apvts.getParameter ("feedback")->convertTo0to1 (0.75f));

        // Save state
        juce::MemoryBlock savedState;
        processor.getStateInformation (savedState);

        // Create new processor and load state
        HarmonicDelayProcessor newProcessor;
        newProcessor.setStateInformation (savedState.getData(), (int) savedState.getSize());

        // Verify values were restored - using convertFrom0to1 to get the actual value
        auto& newApvts = newProcessor.getAPVTS();
        REQUIRE (newApvts.getParameter ("baseTime")->convertFrom0to1 (newApvts.getParameter ("baseTime")->getValue()) == Catch::Approx (0.5f));
        REQUIRE (newApvts.getParameter ("feedback")->convertFrom0to1 (newApvts.getParameter ("feedback")->getValue()) == Catch::Approx (0.75f));
    }
} 