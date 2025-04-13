#pragma once


#include "../params/Params.h"
#include "../processor/PluginContext.h"

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>
//==============================================================================
// Custom component for the delay time control that shows both base and harmonic times
class DelayTimeComponent : public juce::Component,
                         public juce::AudioProcessorValueTreeState::Listener
{
public:
    DelayTimeComponent(PluginContext& pluginContext, const juce::String& paramID);
    ~DelayTimeComponent() override;

    void resized() override;

    // AudioProcessorValueTreeState::Listener
    void parameterChanged(const juce::String& parameterID, float newValue) override;

private:
    void updateHarmonicTimeDisplay();
    float calculateHarmonicTime(float baseTime, float pitchOffset) const;
    juce::String formatTime(float timeInSeconds) const;

    PluginContext& pluginContext_;
    const juce::String baseTimeParamID_;

    std::unique_ptr<juce::Slider> slider;
    std::unique_ptr<juce::Label> baseTimeLabel;
    std::unique_ptr<juce::Label> harmonicTimeLabel;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(DelayTimeComponent)
};
