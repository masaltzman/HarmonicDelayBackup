#pragma once


#include "../utils/BeatDivisionCalculator.h"
#include "../utils/OSLog.h"
#include "../params/Params.h"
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
 * When the plugin is not running in a host, or when the host's playhead is not available,
 * the sequencer uses its own internal clock to step through the sequence.
 */
class PitchStepSequencer
{
public:
    PitchStepSequencer() 
        : internalBpm_(120.0), 
          lastProcessTimeMs_(0),
          internalPpqPosition_(0.0)
    {
        
    }
    
    // ~PitchStepSequencer();

    void setStepsPerQuarter (int stepsPerQuarter) { stepsPerQuarter_ = stepsPerQuarter; }
    
    void setInternalBpm (double bpm) { internalBpm_ = juce::jlimit(20.0, 300.0, bpm); }
    double getInternalBpm() const { return internalBpm_; }

    void setSteps (const std::array<float, 16>& newSteps) { 
        OSLog("Setting steps: " + std::to_string(newSteps[0]));
        steps_ = newSteps; 
        initializeSteps();
    }

    void process (juce::AudioProcessorValueTreeState& apvts, juce::AudioPlayHead* jucePlayHead)
    {
        if (jucePlayHead != nullptr)
        {
            processWithHostClock(apvts, jucePlayHead);
        }
        else
        {
            processWithInternalClock(apvts);
        }
    }
    
    // Reset the internal clock to begin from the start of the sequence
    void resetInternalClock() 
    {
        internalPpqPosition_ = 0.0;
        lastProcessTimeMs_ = juce::Time::getMillisecondCounter();
    }

    // Initialize steps with default values
    void initializeSteps()
    {
        steps_.fill(0.0f);
    }

private:
    void processWithHostClock(juce::AudioProcessorValueTreeState& apvts, juce::AudioPlayHead* jucePlayHead)
    {
        auto positionInfoOpt = BeatDivisionCalculator::getPositionInfo(jucePlayHead);
        if (positionInfoOpt.hasValue())
        {
            auto posInfo = *positionInfoOpt;
            if (posInfo.getPpqPosition().hasValue())
            {
                double ppqPosition = *posInfo.getPpqPosition();
                updateCurrentStep(apvts, ppqPosition);
            }
        }
    }
    
    void processWithInternalClock(juce::AudioProcessorValueTreeState& apvts)
    {
        // Get current time
        auto currentTimeMs = juce::Time::getMillisecondCounter();
        
        // Calculate time elapsed since last process call
        auto elapsedMs = static_cast<double>(currentTimeMs - lastProcessTimeMs_);
        lastProcessTimeMs_ = currentTimeMs;
        
        // Skip if this is the first call or after a long gap
        if (elapsedMs <= 0 || elapsedMs > 1000)
        {
            return;
        }
        
        // Convert elapsed time to PPQ position increment
        // At 120 BPM, 1 quarter note = 500ms, so 1ms = 0.002 ppq
        double ppqIncrement = (elapsedMs / 1000.0) * (internalBpm_ / 60.0);
        
        // Update PPQ position and wrap around after 16 steps
        internalPpqPosition_ += ppqIncrement;
        double stepsInPpq = 16.0 / stepsPerQuarter_;
        if (internalPpqPosition_ >= stepsInPpq)
        {
            internalPpqPosition_ = std::fmod(internalPpqPosition_, stepsInPpq);
        }
        
        // Update the current step based on internal PPQ position
        updateCurrentStep(apvts, internalPpqPosition_);
    }
    
    void updateCurrentStep(juce::AudioProcessorValueTreeState& apvts, double ppqPosition)
    {
        double ppqPerStep = 1.0 / stepsPerQuarter_; // e.g., 4 = 16th notes
        int currentStep = static_cast<int>(ppqPosition / ppqPerStep) % 16;
        
        // Only update if we've moved to a new step
        if (currentStep != lastStep_)
        {
            lastStep_ = currentStep;
            currentValue_ = steps_[currentStep];
            
            // Update the pitch offset parameter
            auto* pitchOffsetParam = apvts.getRawParameterValue(Params::pitchOffsetID);
            if (pitchOffsetParam != nullptr)
            {
                *pitchOffsetParam = currentValue_;
                // OSLog("Step " + std::to_string(currentStep) + " - Setting pitch offset: " + std::to_string(currentValue_));
            }
        }
    }

    std::array<float, 16> steps_{};
    int lastStep_ = -1;
    float currentValue_ = 0.0f;
    int stepsPerQuarter_ = 4; // default to 16th notes
    
    // Internal clock properties
    double internalBpm_;
    juce::uint32 lastProcessTimeMs_;
    double internalPpqPosition_;
};
