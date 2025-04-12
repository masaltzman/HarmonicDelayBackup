#pragma once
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
    const juce::String stepDurationID = "stepDuration";

    // Step duration enum and array
    enum class StepDuration
    {
        FourBars = 0,
        TwoBars,
        OneBar,
        HalfNote,
        HalfNoteTriplet,
        HalfNoteDotted,
        QuarterNote,
        QuarterNoteTriplet,
        QuarterNoteDotted,
        EighthNote,
        EighthNoteTriplet,
        EighthNoteDotted,
        SixteenthNote,
        SixteenthNoteTriplet,
        SixteenthNoteDotted,
        NumDurations  // Keep track of total number of durations
    };

    const juce::StringArray stepDurationNames = {
        "4 bars",
        "2 bars",
        "1 bar",
        "1/2 note",
        "1/2 note triplet",
        "1/2 note dotted",
        "Quarter note",
        "Quarter note triplet",
        "Quarter note dotted",
        "8th note",
        "8th note triplet",
        "8th note dotted",
        "16th note",
        "16th note triplet",
        "16th note dotted"
    };
} 