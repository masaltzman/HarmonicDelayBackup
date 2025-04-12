#pragma once

#include "../processor/HarmonicDelayProcessor.h"
#include "BinaryData.h"
#include "melatonin_inspector/melatonin_inspector.h"
#include "PitchStepSelector.h"
#include "PitchStepSequencerComponent.h"
#include "InternalClockComponent.h"
#include <juce_gui_basics/juce_gui_basics.h>

//==============================================================================
// Custom component for the delay time control that shows both base and harmonic times
class DelayTimeComponent : public juce::Component,
                         public juce::AudioProcessorValueTreeState::Listener
{
public:
    DelayTimeComponent(juce::AudioProcessorValueTreeState& apvts, const juce::String& paramID);
    ~DelayTimeComponent() override;

    void resized() override;

    // AudioProcessorValueTreeState::Listener
    void parameterChanged(const juce::String& parameterID, float newValue) override;

private:
    void updateHarmonicTimeDisplay();
    float calculateHarmonicTime(float baseTime, float pitchOffset) const;
    juce::String formatTime(float timeInSeconds) const;

    juce::AudioProcessorValueTreeState& apvtsRef;
    const juce::String baseTimeParamID;

    std::unique_ptr<juce::Slider> slider;
    std::unique_ptr<juce::Label> baseTimeLabel;
    std::unique_ptr<juce::Label> harmonicTimeLabel;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(DelayTimeComponent)
};

//==============================================================================
// Custom component for the pitch offset control that handles scale-aware stepping
class PitchOffsetComponent : public juce::Component,
                           public juce::AudioProcessorValueTreeState::Listener
{
public:
    PitchOffsetComponent(juce::AudioProcessorValueTreeState& apvts);
    ~PitchOffsetComponent() override;

    void resized() override;

    // AudioProcessorValueTreeState::Listener
    void parameterChanged(const juce::String& parameterID, float newValue) override;

private:
    void updatePitchSteps();
    bool isValidPitchStep(int pitchOffset, int scaleType) const;
    std::vector<int> getValidPitchSteps(int scaleType) const;

    juce::AudioProcessorValueTreeState& apvtsRef;

    std::unique_ptr<juce::Slider> slider;
    std::unique_ptr<juce::Label> label;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PitchOffsetComponent)
};

//==============================================================================
class HarmonicDelayEditor : public juce::AudioProcessorEditor
{
public:
    explicit HarmonicDelayEditor(HarmonicDelayProcessor&, juce::AudioProcessorValueTreeState&);
    ~HarmonicDelayEditor() override;

    //==============================================================================
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    // This reference is provided as a quick way for your editor to
    // access the processor object that created it.
    HarmonicDelayProcessor& processorRef;
    juce::AudioProcessorValueTreeState& apvtsRef;

    // Custom components
    std::unique_ptr<DelayTimeComponent> delayTimeControl;
    std::unique_ptr<PitchOffsetComponent> pitchOffsetControl;
    std::unique_ptr<PitchStepSequencerComponent> pitchStepSequencerComponent;
    std::unique_ptr<InternalClockComponent> internalClockComponent;
    
    // Standard controls
    std::unique_ptr<juce::Slider> feedbackSlider;
    std::unique_ptr<juce::Slider> mixSlider;
    std::unique_ptr<juce::Slider> timeRampSlider;
    std::unique_ptr<juce::ComboBox> scaleTypeBox;
    std::unique_ptr<juce::ToggleButton> timeModeButton;

    // Labels
    std::unique_ptr<juce::Label> feedbackLabel;
    std::unique_ptr<juce::Label> mixLabel;
    std::unique_ptr<juce::Label> timeRampLabel;
    std::unique_ptr<juce::Label> scaleTypeLabel;

    // Parameter attachments
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> feedbackAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> mixAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> timeRampAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> scaleTypeAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> timeModeAttachment;

    // Debug inspector
    std::unique_ptr<melatonin::Inspector> inspector;
    juce::TextButton inspectButton { "Inspect the UI" };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HarmonicDelayEditor)
};
