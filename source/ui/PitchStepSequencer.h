#pragma once

#include "PitchStepSelector.h"
#include <juce_gui_basics/juce_gui_basics.h>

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
class PitchStepSequencer : public juce::Component
{
public:
    PitchStepSequencer();
    ~PitchStepSequencer() override = default;

    void resized() override;

private:
    // Labels
    std::unique_ptr<juce::Label> sequencerLabel;
    std::unique_ptr<juce::Label> stepLengthLabel;
    std::array<std::unique_ptr<juce::Label>, 16> stepNumberLabels;

    // Sequencer components
    std::array<std::unique_ptr<SequencerLED>, 16> sequencerLEDs;
    std::array<std::unique_ptr<PitchStepSelector>, 16> pitchStepBoxes;
    std::unique_ptr<juce::ComboBox> stepDurationBox;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PitchStepSequencer)
}; 