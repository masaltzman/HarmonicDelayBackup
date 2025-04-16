#pragma once

#include "PitchStepSequencer.h"
#include "PluginContext.h"

#include <array>
#include <atomic>
#include <vector>

#include <Snapshots.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>

// Forward declarations
class DelayBuffer;

#if (MSVC)
    #include "ipps.h"
#endif

namespace
{

    // Default values
    constexpr float defaultBaseTime = 0.2f; // 200ms
    constexpr float defaultFeedback = 0.0f;
    constexpr float defaultWetDry = 0.5f; // 50/50
    constexpr float defaultTimeRamp = 0.25f; // 250ms

}

class HarmonicDelayProcessor : public juce::AudioProcessor
{
public:
    HarmonicDelayProcessor();
    ~HarmonicDelayProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;

    juce::dsp::AudioBlock<float> getOversampledBlock (juce::dsp::ProcessContextReplacing<float>& context);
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

    // Get plugin context
    PluginContext& getPluginContext() { return pluginContext; }
    const PluginContext& getPluginContext() const { return pluginContext; }

    // Public for testing
    float calculateDelayTimeSeconds (juce::AudioPlayHead* playHead) const;
    float calculatePitchModifiedDelay (float baseTimeSeconds) const;
    float getSmoothedDelayTime() const;

    // Method for UI to update sequencer steps
    void setStepValueFromUI (int index, float value);

    // Method to set internal BPM for when playhead is unavailable
    void setInternalSequencerBpm (double bpm) { pitchStepSequencer_.setInternalBpm (bpm); }
    double getInternalSequencerBpm() const { return pitchStepSequencer_.getInternalBpm(); }
    int getSequencerCurrentStep() const { return pitchStepSequencer_.getCurrentStep(); }

private:
    // Helper methods
    void initializeParameters();
    void updateSmoothedValues (juce::AudioPlayHead* playHead);
    void updatePitchStepSequencer (juce::AudioPlayHead* playHead);
    // Parameter management
    juce::AudioProcessorValueTreeState apvts;
    PluginContext pluginContext;
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    // Delay buffer management
    Snapshot::Source<DelayBuffer> delayBufferSource;
    std::atomic<double> currentSampleRate { 44100.0 };

    // Parameter smoothing
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> smoothedDelayTime;
    std::vector<float> smoothedValuesForBlock;
    float lastRampTime { -1.0f }; // To track changes in ramp time parameter
    std::atomic<float> currentSmoothedDelayTime { 0.0f };

    // Pitch step sequencing
    PitchStepSequencer pitchStepSequencer_;
    std::array<float, 16> pendingSteps {};
    std::atomic<bool> stepsNeedUpdate { false };

    Snapshot::Source<juce::dsp::IIR::Filter<float>> filterSource_;
    Snapshot::Source<juce::dsp::Oversampling<float>> oversampler_;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HarmonicDelayProcessor)
};