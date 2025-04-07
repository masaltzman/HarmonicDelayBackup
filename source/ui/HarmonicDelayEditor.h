#pragma once

#include "../processor/HarmonicDelayProcessor.h"
#include "BinaryData.h"
#include "melatonin_inspector/melatonin_inspector.h"

//==============================================================================
class HarmonicDelayEditor : public juce::AudioProcessorEditor
{
public:
    explicit HarmonicDelayEditor (HarmonicDelayProcessor&, juce::AudioProcessorValueTreeState&);
    ~HarmonicDelayEditor() override;

    //==============================================================================
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    // This reference is provided as a quick way for your editor to
    // access the processor object that created it.
    HarmonicDelayProcessor& processorRef;
    std::unique_ptr<melatonin::Inspector> inspector;
    juce::TextButton inspectButton { "Inspect the UI" };
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HarmonicDelayEditor)
};
