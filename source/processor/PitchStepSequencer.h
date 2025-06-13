#pragma once

#include "../utils/OSLog.h"
#include <juce_core/juce_core.h>
#include <juce_dsp/juce_dsp.h>

#include <array>

/**
 * @class PitchStepSequencer
 * 
 * A 16-step sequencer for modulating pitch offset values in the Harmonic Delay plugin.
 * This class tracks the current playback position from the host DAW and uses it to
 * determine which step in the sequence is currently active. Each step can store a pitch 
 * offset value that modifies the delay time (and consequently pitch) of the delay effect.
 *  
 * The sequencer synchronizes to the host tempo and provides options to set the step
 * resolution (e.g., 16th notes when stepsPerQuarter=4). It reads the pitch offset
 * parameter from the AudioProcessorValueTreeState but doesn't directly modify it.
 * 
 * Uses a unified PPQ-based timing system:
 * - In hosted mode: Uses the host's PPQ position directly for accurate beat alignment
 * - In standalone mode: Calculates PPQ position from sample time and internal BPM
 */
class PitchStepSequencer
{
public:
    PitchStepSequencer()
        : internalBpm_ (120.0),
          sampleRate_ (44100.0)
    {
    }

    // ~PitchStepSequencer();

    void setStepsPerQuarter (float stepsPerQuarter) { stepsPerQuarter_ = stepsPerQuarter; }

    void setInternalBpm (double bpm) { internalBpm_ = juce::jlimit (20.0, 300.0, bpm); }
    double getInternalBpm() const { return internalBpm_; }
    
    void setSampleRate(double sampleRate) { sampleRate_ = sampleRate; }

    void setSteps (const std::array<float, 16>& newSteps)
    {
        steps_ = newSteps;
        // for (int i = 0; i < 16; i++)
        // {
        //     DBG ("AFTER SETTING STEPS:step " << i << ": " << steps_[i]);
        // }
    }

    auto getSteps() const { return steps_; }    

    int getCurrentStep() const { return lastStep_; }

    // Get the value at a specified step index
    float getStepValue(int stepIndex) const
    {
        if (stepIndex >= 0 && stepIndex < static_cast<int>(steps_.size()))
            return steps_[static_cast<size_t>(stepIndex)];
        return 0.0f;
    }

    void process (juce::Optional<juce::AudioPlayHead::PositionInfo> positionInfo)
    {
        if (!positionInfo.hasValue())
            return;
            
        auto info = *positionInfo;
        
        // Get current PPQ position - either from host or calculate from time
        double currentPpqPosition = 0.0;
        
        if (info.getPpqPosition().hasValue())
        {
            // Host provides PPQ position - use it directly
            currentPpqPosition = *info.getPpqPosition();
            // Use host's BPM if available
            if (info.getBpm().hasValue())
                currentBpm_ = *info.getBpm();
        }
        else
        {
            // Fallback: compute PPQ manually from timeInSamples
            auto timeInSamplesOpt = info.getTimeInSamples();
            auto bpmOpt = info.getBpm();
            
            double timeInSamples = timeInSamplesOpt.hasValue() ? static_cast<double>(*timeInSamplesOpt) : 0.0;
            currentBpm_ = bpmOpt.hasValue() ? *bpmOpt : internalBpm_;
            
            double ppqPerSecond = currentBpm_ / 60.0;
            currentPpqPosition = (timeInSamples / sampleRate_) * ppqPerSecond;
        }
        
        // Calculate which step we're on
        double ppqPerStep = 1.0 / stepsPerQuarter_; // e.g., 4 = 16th notes
        int currentStep = static_cast<int> (currentPpqPosition / ppqPerStep) % 16;
        
        // Only update if we've moved to a new step
        if (currentStep != lastStep_)
        {
            lastStep_ = currentStep;
            currentValue_ = steps_[static_cast<size_t>(currentStep)];
            
           
        }
    }

    // Initialize steps with default values
    void initializeSteps()
    {
        steps_.fill (0.0f);
    }

private:
    std::array<float, 16> steps_ {};
    std::atomic<int> lastStep_ = -1;
    std::atomic<float> currentValue_ = 0.0f;

    // this is the value of the enum in Params.h, it will be converted to an
    // index into Params::divisionsPerQuarter in HarmonicDelayProcessor.cpp to
    // get the number of steps per quarter note.
    float stepsPerQuarter_ = 2.0f; // "1 bar" is index 2 which is .25 steps per quarter note
    // Timing properties
    double internalBpm_;     // BPM to use when host doesn't provide one
    double currentBpm_ = 120.0; // Current effective BPM (host or internal)
    double sampleRate_;      // Current sample rate for PPQ calculations
};
