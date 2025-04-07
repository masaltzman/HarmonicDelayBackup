#pragma once

#include <vector>
#include <string>
#include <cmath> // For std::floor
#include <juce_core/juce_core.h> // For juce::jlimit, juce::String
#include <juce_audio_basics/juce_audio_basics.h> // For juce::Optional, AudioPlayHead


/**
 * @brief Handles calculations related to beat divisions for delay times.
 *
 * Provides definitions for common beat divisions and static methods
 * to calculate delay times based on host BPM and a normalized parameter value.
 */
class BeatDivisionCalculator
{
public:
    // Structure to hold information about a beat division
    struct BeatDivision
    {
        std::string name;       // User-facing name (e.g., "1/4", "1/8T")
        float       multiplier; // Multiplier relative to one bar (e.g., 0.25 for 1/4)
    };

    /**
     * @brief Gets the static list of defined beat divisions.
     * @return Const reference to the vector of BeatDivision structs.
     */
    static const std::vector<BeatDivision>& getDivisions();

    /**
     * @brief Gets the total number of defined beat divisions.
     * @return Number of divisions.
     */
    static size_t getNumDivisions();

    /**
     * @brief Finds the index of the beat division closest to the given normalized value.
     * @param normalizedValue A value between 0.0 and 1.0 representing the parameter state.
     * @return The index in the divisions list, or -1 if no divisions are defined.
     */
    static int findClosestDivisionIndex(float normalizedValue);

    /**
     * @brief Gets the multiplier for the beat division corresponding to the normalized value.
     * @param normalizedValue A value between 0.0 and 1.0.
     * @return The beat division multiplier (relative to one bar), defaults to 1.0f on error.
     */
    static float getMultiplier(float normalizedValue);

     /**
     * @brief Gets the display name for the beat division corresponding to the normalized value.
     * @param normalizedValue A value between 0.0 and 1.0.
     * @return The string name (e.g., "1/4"), defaults to "N/A" on error.
     */
    static std::string getName(float normalizedValue);

    /**
     * @brief Calculates the delay time in seconds based on beat division.
     *
     * Takes the normalized value from the baseTime parameter, determines the
     * corresponding beat division, and calculates the delay time using the
     * host's BPM and time signature.
     *
     * @param normalizedBaseTimeValue The normalized value (0.0 to 1.0) from the baseTime parameter.
     * @param bpm The current Beats Per Minute from the host.
     * @param timeSigNumerator The numerator of the current time signature (e.g., 4 for 4/4).
     * @return The calculated delay time in seconds. Returns 0.0 if BPM is invalid.
     */
    static float calculateDelaySeconds(float normalizedBaseTimeValue, double bpm, double timeSigNumerator);

     /**
      * @brief Gets position info from the playhead safely.
      * @param playhead Pointer to the host's AudioPlayHead.
      * @return Optional containing position info if available and valid. Returns empty Optional otherwise.
     */
     static juce::Optional<juce::AudioPlayHead::PositionInfo> getPositionInfo (juce::AudioPlayHead* playhead);


private:
     // Prevent instantiation - all methods are static
    BeatDivisionCalculator() = delete;

}; 