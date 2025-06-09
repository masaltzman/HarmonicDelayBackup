#pragma once

#include "PitchStepSelector.h"
#include "../processor/PluginContext.h"

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>

//==============================================================================
// Custom component for the sequencer LED
class SequencerLED : public juce::Component
{
public:
    SequencerLED();
    ~SequencerLED() override = default;

    void paint(juce::Graphics&) override;
    void setState(bool isOn);

private:
    bool isOn = false;
    static constexpr float ledSize = 20.0f;
    static constexpr float ledMargin = 2.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SequencerLED)
};

//==============================================================================
class PitchStepSequencerComponent : public juce::Component,
                                    private juce::Timer
{
public:
    PitchStepSequencerComponent(PluginContext& pluginContext);
    ~PitchStepSequencerComponent() override;

    void resized() override;
    
    // Method to update step value in processor
    void updateStepValue(size_t index, float value);

    // New method to update UI from processor state
    void updateUIFromProcessorState();

private:
    // Timer callback to update the LEDs
    void timerCallback() override;
    
    // Keep track of the currently active step
    int currentStep_ = -1;
    
    // Reference to the processor's APVTS
    PluginContext& pluginContext_;
    
    // Labels
    std::unique_ptr<juce::Label> sequencerLabel;
    std::unique_ptr<juce::Label> stepLengthLabel;
    std::array<std::unique_ptr<juce::Label>, 16> stepNumberLabels;

    // Sequencer components
    std::array<std::unique_ptr<SequencerLED>, 16> sequencerLEDs;
    std::array<std::unique_ptr<PitchStepSelector>, 16> pitchStepBoxes;
    std::unique_ptr<juce::ComboBox> stepDurationBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> stepDurationAttachment;
    
    // Sequencer active toggle
    std::unique_ptr<juce::ToggleButton> sequencerActiveToggle_;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> sequencerActiveAttachment_;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PitchStepSequencerComponent)
}; 