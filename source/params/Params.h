#pragma once
#include <vector>
#include <string>
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_core/juce_core.h> // For String

namespace Params
{
    // Delay time limits
    constexpr float minDelaySeconds = 0.01f;
    constexpr float maxDelaySeconds = 8.0f;

    // --- Parameter IDs ---
    const juce::String baseTimeID = "baseTime";
    const juce::String pitchOffsetID = "pitchOffset";
    const juce::String scaleTypeID = "scaleType";
    const juce::String timeModeID = "timeMode";
    const juce::String feedbackID = "feedback";
    const juce::String wetDryMixID = "wetDryMix";
    const juce::String timeRampID = "timeRamp";

} 