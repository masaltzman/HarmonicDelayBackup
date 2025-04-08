#include "../source/params/Params.h"
#include "../source/processor/HarmonicDelayProcessor.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>
#include <iostream>

TEST_CASE ("HarmonicDelayProcessor - Basic Setup", "[processor]")
{
    HarmonicDelayProcessor processor;
    auto& apvts = processor.getAPVTS();

    SECTION ("Parameter Initialization")
    {
        // We need to check the actual values using the AudioProcessor's parameter interface
        auto* baseTimeParam = apvts.getParameter (Params::baseTimeID);
        auto* feedbackParam = apvts.getParameter (Params::feedbackID);
        auto* wetDryParam = apvts.getParameter (Params::wetDryMixID);
        auto* timeRampParam = apvts.getParameter (Params::timeRampID);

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
        auto* pitchOffset = dynamic_cast<juce::AudioParameterInt*> (apvts.getParameter (Params::pitchOffsetID));
        REQUIRE (pitchOffset != nullptr);
        REQUIRE (pitchOffset->getRange().getStart() == -12);
        REQUIRE (pitchOffset->getRange().getEnd() == 12);

        auto* feedback = dynamic_cast<juce::AudioParameterFloat*> (apvts.getParameter (Params::feedbackID));
        REQUIRE (feedback != nullptr);
        REQUIRE (feedback->getNormalisableRange().end == Catch::Approx (0.95f));
    }

    SECTION ("Parameter Value Changes")
    {
        // Test setting and getting parameter values
        apvts.getParameter (Params::baseTimeID)->setValueNotifyingHost (apvts.getParameter (Params::baseTimeID)->convertTo0to1 (0.5f));
        REQUIRE (apvts.getParameter (Params::baseTimeID)->convertFrom0to1 (apvts.getParameter (Params::baseTimeID)->getValue()) == Catch::Approx (0.5f));

        apvts.getParameter (Params::feedbackID)->setValueNotifyingHost (apvts.getParameter (Params::feedbackID)->convertTo0to1 (0.5f));
        REQUIRE (apvts.getParameter (Params::feedbackID)->convertFrom0to1 (apvts.getParameter (Params::feedbackID)->getValue()) == Catch::Approx (0.5f));
    }

    SECTION ("State Save/Load")
    {
        auto* baseTimeParam = dynamic_cast<juce::AudioParameterFloat*> (apvts.getParameter (Params::baseTimeID));
        *baseTimeParam = baseTimeParam->convertTo0to1 (4.0f);

        auto* feedbackParam = dynamic_cast<juce::AudioParameterFloat*> (apvts.getParameter (Params::feedbackID));
        *feedbackParam = feedbackParam->convertTo0to1 (0.5f);

        auto* wetDryParam = dynamic_cast<juce::AudioParameterFloat*> (apvts.getParameter (Params::wetDryMixID));
        *wetDryParam = 0.5f;

        auto* timeRampParam = dynamic_cast<juce::AudioParameterFloat*> (apvts.getParameter (Params::timeRampID));
        *timeRampParam = timeRampParam->convertTo0to1 (0.4f);

        auto* pitchOffsetParam = dynamic_cast<juce::AudioParameterInt*> (apvts.getParameter (Params::pitchOffsetID));
        *pitchOffsetParam = -1;

        // Save state
        juce::MemoryBlock savedState;
        processor.getStateInformation (savedState);

        // Create new processor and load state
        HarmonicDelayProcessor newProcessor;
        newProcessor.setStateInformation (savedState.getData(), (int) savedState.getSize());

        // Verify values were restored - using convertFrom0to1 to get the actual value
        auto& newApvts = newProcessor.getAPVTS();

        auto* newBaseTimeParam = dynamic_cast<juce::AudioParameterFloat*> (newApvts.getParameter (Params::baseTimeID));
        REQUIRE_THAT (newBaseTimeParam->get(), Catch::Matchers::WithinRel (newBaseTimeParam->convertTo0to1 (4.0f), 0.01f));

        auto* newFeedbackParam = dynamic_cast<juce::AudioParameterFloat*> (newApvts.getParameter (Params::feedbackID));
        REQUIRE_THAT (newFeedbackParam->get(), Catch::Matchers::WithinRel (newFeedbackParam->convertTo0to1 (0.5f), 0.01f));

        auto* newWetDryParam = dynamic_cast<juce::AudioParameterFloat*> (newApvts.getParameter (Params::wetDryMixID));
        REQUIRE_THAT (newWetDryParam->get(), Catch::Matchers::WithinRel (0.5f, 0.01f));

        auto* newTimeRampParam = dynamic_cast<juce::AudioParameterFloat*> (newApvts.getParameter (Params::timeRampID));
        REQUIRE_THAT (newTimeRampParam->get(), Catch::Matchers::WithinRel (newTimeRampParam->convertTo0to1 (0.4f), 0.01f));

        auto* newPitchOffsetParam = dynamic_cast<juce::AudioParameterInt*> (newApvts.getParameter (Params::pitchOffsetID));
        REQUIRE (newPitchOffsetParam->get() == -1);
    }
}