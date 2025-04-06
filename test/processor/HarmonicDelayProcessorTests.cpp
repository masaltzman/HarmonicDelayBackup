#include <catch2/catch_test_macros.hpp>
#include <catch2/catch_approx.hpp>
#include "../../source/processor/HarmonicDelayProcessor.h"

TEST_CASE("HarmonicDelayProcessor - Basic Setup", "[processor]")
{
    HarmonicDelayProcessor processor;
    auto& apvts = processor.getAPVTS();
    
    SECTION("Parameter Initialization")
    {
        // Check default values
        REQUIRE(apvts.getParameter("baseTime")->getValue() == Catch::Approx(0.2f));
        REQUIRE(apvts.getParameter("feedback")->getValue() == Catch::Approx(0.0f));
        REQUIRE(apvts.getParameter("wetDryMix")->getValue() == Catch::Approx(0.5f));
        REQUIRE(apvts.getParameter("timeRamp")->getValue() == Catch::Approx(0.25f));
        
        // Check parameter ranges
        REQUIRE(apvts.getParameter("pitchOffset")->getNormalisableRange().start == -12.0f);
        REQUIRE(apvts.getParameter("pitchOffset")->getNormalisableRange().end == 12.0f);
        REQUIRE(apvts.getParameter("feedback")->getNormalisableRange().end == 0.95f);
    }
    
    SECTION("Delay Buffer Management")
    {
        // Before prepare, buffer should be nullptr
        processor.prepareToPlay(44100.0, 512);
        
        // After prepare, buffer should be allocated
        processor.releaseResources();
        // After release, buffer should be nullptr again
    }
    
    SECTION("Parameter Value Changes")
    {
        // Test setting and getting parameter values
        apvts.getParameter("baseTime")->setValueNotifyingHost(0.5f); // 500ms
        REQUIRE(apvts.getParameter("baseTime")->getValue() == Catch::Approx(0.5f));
        
        apvts.getParameter("feedback")->setValueNotifyingHost(0.5f); // 50%
        REQUIRE(apvts.getParameter("feedback")->getValue() == Catch::Approx(0.5f));
    }
    
    SECTION("State Save/Load")
    {
        // Set some non-default values
        apvts.getParameter("baseTime")->setValueNotifyingHost(0.5f);
        apvts.getParameter("feedback")->setValueNotifyingHost(0.75f);
        
        // Save state
        juce::MemoryBlock savedState;
        processor.getStateInformation(savedState);
        
        // Create new processor and load state
        HarmonicDelayProcessor newProcessor;
        newProcessor.setStateInformation(savedState.getData(), (int)savedState.getSize());
        
        // Verify values were restored
        auto& newApvts = newProcessor.getAPVTS();
        REQUIRE(newApvts.getParameter("baseTime")->getValue() == Catch::Approx(0.5f));
        REQUIRE(newApvts.getParameter("feedback")->getValue() == Catch::Approx(0.75f));
    }
} 