#pragma once


#include "../processor/PluginContext.h"
#include <juce_core/juce_core.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include "../params/Params.h"
#include <vector>
#include <algorithm>
//==============================================================================
// Custom component for the pitch offset control that handles scale-aware stepping
class PitchOffsetComponent : public juce::Component,
                           public juce::AudioProcessorValueTreeState::Listener
{
public:
    PitchOffsetComponent(PluginContext& pluginContext);
    ~PitchOffsetComponent() override;

    void resized() override;

    // AudioProcessorValueTreeState::Listener
    void parameterChanged(const juce::String& parameterID, float newValue) override;

private:
    void updatePitchSteps();
    bool isValidPitchStep(int pitchOffset, int scaleType) const;
    std::vector<int> getValidPitchSteps(int scaleType) const;

    PluginContext& pluginContext;

    std::unique_ptr<juce::Slider> slider;
    std::unique_ptr<juce::Label> label;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PitchOffsetComponent)
}; 