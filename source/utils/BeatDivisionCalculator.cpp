#include "BeatDivisionCalculator.h"

// Define the static list of beat divisions
const std::vector<BeatDivisionCalculator::BeatDivision>& BeatDivisionCalculator::getDivisions()
{
    // Using C++11 thread-safe static initialization
    static const std::vector<BeatDivision> divisions = {
        { "4 Bars",   4.0f },
        { "2 Bars",   2.0f },
        { "1 Bar",    1.0f },
        { "1/2",      0.5f },
        { "1/2T",     0.5f * (2.0f / 3.0f) }, // Triplet half note
        { "1/4",      0.25f },
        { "1/4D",     0.25f * 1.5f },         // Dotted quarter
        { "1/4T",     0.25f * (2.0f / 3.0f) },// Triplet quarter
        { "1/8",      0.125f },
        { "1/8D",     0.125f * 1.5f },        // Dotted eighth
        { "1/8T",     0.125f * (2.0f / 3.0f) },// Triplet eighth
        { "1/16",     0.0625f },
        { "1/16D",    0.0625f * 1.5f },       // Dotted sixteenth
        { "1/16T",    0.0625f * (2.0f / 3.0f) },// Triplet sixteenth
        { "1/32",     0.03125f },
        // Add more divisions if needed (ensure order makes sense for UI/mapping)
    };
    return divisions;
}

// Get the number of divisions
size_t BeatDivisionCalculator::getNumDivisions()
{
    return getDivisions().size();
}

// Find the closest index based on normalized value
int BeatDivisionCalculator::findClosestDivisionIndex(float normalizedValue)
{
    auto numDivisions = getNumDivisions();
    if (numDivisions == 0) return -1;

    // Map normalized value (0-1) to an index (0 to numDivisions-1)
    // Ensure that 1.0 maps to the last index correctly by carefully scaling
    // Multiply by (numDivisions - epsilon) to avoid 1.0 mapping to numDivisions
    int index = static_cast<int>(std::floor(normalizedValue * (static_cast<float>(numDivisions) - 0.0001f) ));

    // Clamp index to be within valid range [0, numDivisions - 1]
    return juce::jlimit(0, static_cast<int>(numDivisions - 1), index);
}

// Get the multiplier from normalized value
float BeatDivisionCalculator::getMultiplier(float normalizedValue)
{
    int index = findClosestDivisionIndex(normalizedValue);
    if (index < 0 || static_cast<size_t>(index) >= getNumDivisions())
    {
        // DBG("BeatDivisionCalculator::getMultiplier - Invalid index for normalized value: " + juce::String(normalizedValue));
        return 1.0f; // Default to 1 bar if something went wrong
    }
    return getDivisions()[static_cast<size_t>(index)].multiplier;
}

// Get the name from normalized value
std::string BeatDivisionCalculator::getName(float normalizedValue)
{
    int index = findClosestDivisionIndex(normalizedValue);
     if (index < 0 || static_cast<size_t>(index) >= getNumDivisions())
    {
        // DBG("BeatDivisionCalculator::getName - Invalid index for normalized value: " + juce::String(normalizedValue));
        return "N/A";
    }
    return getDivisions()[static_cast<size_t>(index)].name;
}

// Calculate delay in seconds
float BeatDivisionCalculator::calculateDelaySeconds(float normalizedBaseTimeValue, double bpm, double timeSigNumerator)
{
    // Basic validation
    if (bpm <= 0)
    {
        // DBG("BeatDivisionCalculator::calculateDelaySeconds - Invalid BPM: " + juce::String(bpm));
        return 0.0f; // Cannot calculate without valid BPM
    }
    if (timeSigNumerator <= 0)
    {
        // DBG("BeatDivisionCalculator::calculateDelaySeconds - Invalid Time Signature Numerator: " + juce::String(timeSigNumerator));
        timeSigNumerator = 4.0; // Default to 4 if invalid
    }

    // Calculate the duration of one bar in seconds
    // secondsPerBeat = 60.0 / bpm
    // secondsPerBar = secondsPerBeat * timeSigNumerator
    double secondsPerBar = (60.0 / bpm) * timeSigNumerator;

    // Get the multiplier for the selected beat division
    float divisionMultiplier = getMultiplier(normalizedBaseTimeValue);

    // Calculate final delay time
    return static_cast<float>(secondsPerBar * divisionMultiplier);
}


// Safely get position info from playhead, adapted from working example
juce::Optional<juce::AudioPlayHead::PositionInfo> BeatDivisionCalculator::getPositionInfo (juce::AudioPlayHead* playhead)
{
    if (playhead != nullptr)
    {
        // Get position info without specific flags
        auto positionInfoOpt = playhead->getPosition();

        if (positionInfoOpt.hasValue())
        {
            // Dereference the main optional to get the PositionInfo struct
            const auto& pi = *positionInfoOpt;

            // Now check the optional members within the struct
            auto bpmOpt = pi.getBpm();
            auto timeSigOpt = pi.getTimeSignature();

            // Check if both BPM and TimeSignature have valid values
            if (bpmOpt.hasValue() && timeSigOpt.hasValue() &&
                *bpmOpt > 0.0 && timeSigOpt->numerator > 0)
            {
                 // All checks passed, the PositionInfo is valid for our needs
                 return positionInfoOpt;
            }
            // else { DBG("BPM/TimeSig invalid or missing within PositionInfo"); }
        }
        // else { DBG("Could not get PositionInfo from playhead"); }
    }
    // else { DBG("Playhead null"); }

    // If any check failed, return empty
    return juce::Optional<juce::AudioPlayHead::PositionInfo>();
} 