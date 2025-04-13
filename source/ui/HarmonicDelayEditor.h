#pragma once

#include "../processor/HarmonicDelayProcessor.h"
#include "../processor/PluginContext.h"
// #include "BinaryData.h"
#include "melatonin_inspector/melatonin_inspector.h"
#include "PitchStepSelector.h"
#include "PitchStepSequencerComponent.h"
#include "InternalClockComponent.h"
#include "DelayTimeComponent.h"
#include "PitchOffsetComponent.h"
#include <juce_gui_basics/juce_gui_basics.h>

//==============================================================================
class HarmonicDelayEditor : public juce::AudioProcessorEditor
{
public:
    explicit HarmonicDelayEditor(HarmonicDelayProcessor&, PluginContext&);
    ~HarmonicDelayEditor() override;

    //==============================================================================
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    // This reference is provided as a quick way for your editor to
    // access the processor object that created it.
    HarmonicDelayProcessor& processorRef;
    PluginContext& pluginContext;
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
