#pragma once

#include "PitchStepSequencer.h"

#include <atomic>
#include <vector>
#include <array>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include <Snapshots.h>

// Forward declarations
class DelayBuffer;

#if (MSVC)
#include "ipps.h"
#endif

class HarmonicDelayProcessor : public juce::AudioProcessor
{
public:
    HarmonicDelayProcessor();
    ~HarmonicDelayProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;

    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override;

    const juce::String getName() const override;

    bool acceptsMidi() const override;
    bool producesMidi() const override;
    bool isMidiEffect() const override;
    double getTailLengthSeconds() const override;

    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int index, const juce::String& newName) override;

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // Parameter access for UI
    juce::AudioProcessorValueTreeState& getAPVTS() { return apvts; }
    const juce::AudioProcessorValueTreeState& getAPVTS() const { return apvts; }
    
    // Public for testing
    float calculateDelayTimeSeconds(juce::AudioPlayHead* playHead) const;
    float calculatePitchModifiedDelay(float baseTimeSeconds) const;
    float getSmoothedDelayTime() const;
    
    // Method for UI to update sequencer steps
    void setStepValueFromUI(int index, float value);
    
    // Method to set internal BPM for when playhead is unavailable
    void setInternalSequencerBpm(double bpm) { pitchStepSequencer_.setInternalBpm(bpm); }
    double getInternalSequencerBpm() const { return pitchStepSequencer_.getInternalBpm(); }
    
    // Methods to control the internal sequencer clock
    void startInternalClock() 
    { 
        pitchStepSequencer_.resetInternalClock(); 
        isInternalClockRunning_ = true; 
    }
    
    void stopInternalClock() { isInternalClockRunning_ = false; }
    bool isInternalClockRunning() const { return isInternalClockRunning_; }

private:
    // Helper methods
    void initializeParameters();
    void updateSmoothedValues(juce::AudioPlayHead* playHead);
    void updatePitchStepSequencer(juce::AudioPlayHead* playHead);
    // Parameter management
    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    // Delay buffer management
    Snapshot::Source<DelayBuffer> delayBufferSource;
    std::atomic<double> currentSampleRate { 44100.0 };
    
    // Parameter smoothing
    juce::SmoothedValue<float> smoothedDelayTime;
    std::vector<float> smoothedValuesForBlock;
    float lastRampTime { -1.0f }; // To track changes in ramp time parameter
    std::atomic<float> currentSmoothedDelayTime { 0.0f };
    
    // Pitch step sequencing
    PitchStepSequencer pitchStepSequencer_;
    std::array<float, 16> pendingSteps{};
    std::atomic<bool> stepsNeedUpdate { false };
    
    // Internal clock tracking
    bool wasUsingInternalClock_ { false };
    std::atomic<bool> isInternalClockRunning_ { false };
    
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HarmonicDelayProcessor)
};