#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_core/juce_core.h> // For String

namespace Params
{
    // Delay time limits
    constexpr float minDelaySeconds = 0.01f;
    constexpr float maxDelaySeconds = 2.0f;

    // --- Parameter IDs ---
    const juce::String baseTimeID = "baseTime";
    const juce::String pitchOffsetID = "pitchOffset";
    const juce::String scaleTypeID = "scaleType";
    const juce::String timeModeID = "timeMode";
    const juce::String feedbackID = "feedback";
    const juce::String wetDryMixID = "wetDryMix";
    const juce::String timeRampID = "timeRamp";
    const juce::String stepDurationID = "stepDuration";
    const juce::String sequencerActiveID = "sequencerActive";
    const juce::String freezeID = "freeze";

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

    // Maps each StepDuration to its divisions per quarter note
    // Values < 1 mean multiple quarters per step, values > 1 mean multiple steps per quarter
    const float divisionsPerQuarter[] = {
        0.0625f,  // 4 bars (1/16 step per quarter)
        0.125f,   // 2 bars (1/8 step per quarter)
        0.25f,    // 1 bar (1/4 step per quarter)
        0.5f,     // Half note (1/2 step per quarter)
        0.75f,    // Half note triplet (3/4 step per quarter)
        0.33333f, // Half note dotted (1/3 step per quarter)
        1.0f,     // Quarter note (1 step per quarter)
        1.5f,     // Quarter note triplet (1.5 steps per quarter)
        0.66667f, // Quarter note dotted (2/3 step per quarter)
        2.0f,     // 8th note (2 steps per quarter)
        3.0f,     // 8th note triplet (3 steps per quarter)
        1.33333f, // 8th note dotted (4/3 steps per quarter)
        4.0f,     // 16th note (4 steps per quarter)
        6.0f,     // 16th note triplet (6 steps per quarter)
        2.66667f  // 16th note dotted (8/3 steps per quarter)
    };
} 