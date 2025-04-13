#include "PitchStepSequencerComponent.h"
#include "../params/Params.h"
#include "../processor/HarmonicDelayProcessor.h"

//==============================================================================
SequencerLED::SequencerLED()
{
    setSize(static_cast<int>(ledSize), static_cast<int>(ledSize));
}

void SequencerLED::paint(juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();
    bounds = bounds.reduced(ledMargin);

    g.setColour(isOn ? juce::Colours::red : juce::Colours::red.darker(0.5f));
    g.fillEllipse(bounds);
}

void SequencerLED::setState(bool newState)
{
    if (isOn != newState)
    {
        isOn = newState;
        repaint();
    }
}

//==============================================================================
PitchStepSequencerComponent::PitchStepSequencerComponent(PluginContext& pluginContext)
    : pluginContext_(pluginContext)
{
    // Create sequencer label
    sequencerLabel = std::make_unique<juce::Label>("Sequencer Label", "Delay Time Sequencer");
    sequencerLabel->setJustificationType(juce::Justification::centred);
    addAndMakeVisible(sequencerLabel.get());

    // Create step length label
    stepLengthLabel = std::make_unique<juce::Label>("Step Length Label", "Step Length");
    stepLengthLabel->setJustificationType(juce::Justification::centredRight);
    addAndMakeVisible(stepLengthLabel.get());

    // Create step number labels
    for (size_t i = 0; i < 16; ++i)
    {
        stepNumberLabels[i] = std::make_unique<juce::Label>("Step " + juce::String(i + 1), juce::String(i + 1));
        stepNumberLabels[i]->setJustificationType(juce::Justification::centred);
        addAndMakeVisible(stepNumberLabels[i].get());
    }

    // Create sequencer LEDs
    for (auto& led : sequencerLEDs)
    {
        led = std::make_unique<SequencerLED>();
        addAndMakeVisible(led.get());
    }

    // Create pitch offset combo boxes
    for (size_t i = 0; i < 16; ++i)
    {
        // Create pitch choices
        juce::StringArray pitchChoices;
        for (int j = -12; j <= 12; ++j)
        {
            pitchChoices.add(juce::String(j));
        }
        
        // Capture the i value for the lambda
        const size_t stepIndex = i;
        
        pitchStepBoxes[i] = std::make_unique<PitchStepSelector>(pitchChoices, 
            [this, stepIndex](int choice) {
                // Convert the choice (index) to actual pitch value
                updateStepValue(stepIndex, static_cast<float>(choice - 12));
            });
        addAndMakeVisible(pitchStepBoxes[i].get());
    }

    // Create step duration combo box
    stepDurationBox = std::make_unique<juce::ComboBox>();
    for (int i = 0; i < static_cast<int>(Params::StepDuration::NumDurations); ++i)
    {
        // Add 1 to the ID since JUCE ComboBox IDs start at 1
        stepDurationBox->addItem(Params::stepDurationNames[i], i + 1);
    }
    stepDurationBox->setSelectedId(static_cast<int>(Params::StepDuration::QuarterNote) + 1); // Select quarter note by default
    addAndMakeVisible(stepDurationBox.get());

    // Create the attachment
    stepDurationAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
        pluginContext_.getAPVTS(), Params::stepDurationID, *stepDurationBox);
}

void PitchStepSequencerComponent::updateStepValue(size_t index, float value)
{
    // We need the parent processor, but PitchStepSequencerComponent is just a Component,
    // not an AudioProcessorEditor. We need to find our parent and get access to the processor.
    if (auto* editor = findParentComponentOfClass<juce::AudioProcessorEditor>())
    {
        if (auto* processor = dynamic_cast<HarmonicDelayProcessor*>(editor->getAudioProcessor()))
        {
            processor->setStepValueFromUI(static_cast<int>(index), value);
        }
    }
}

void PitchStepSequencerComponent::resized()
{
    auto bounds = getLocalBounds().reduced(0, 20); // Add vertical padding
    
    // Row 1: Sequencer label
    sequencerLabel->setBounds(bounds.removeFromTop(30));
    
    // Row 2: Step length control
    auto stepLengthRow = bounds.removeFromTop(40);
    stepLengthLabel->setBounds(stepLengthRow.removeFromLeft(100));
    stepDurationBox->setBounds(stepLengthRow.removeFromLeft(150));
    
    // Row 3: Step numbers
    auto stepNumbersRow = bounds.removeFromTop(30);
    const int ledSpacing = 36;
    const int startX = 18;
    
    for (size_t i = 0; i < 16; ++i)
    {
        stepNumberLabels[i]->setBounds(startX + (static_cast<int>(i) * ledSpacing), stepNumbersRow.getY(), 30, 20);
    }
    
    // Row 4: LEDs
    auto ledsRow = bounds.removeFromTop(40);
    for (size_t i = 0; i < 16; ++i)
    {
        sequencerLEDs[i]->setBounds(startX + (static_cast<int>(i) * ledSpacing), ledsRow.getY(), 20, 20);
    }
    
    // Row 5: Pitch offset combo boxes
    auto pitchBoxesRow = bounds.removeFromTop(40);
    for (size_t i = 0; i < 16; ++i)
    {
        pitchStepBoxes[i]->setBounds(startX + (static_cast<int>(i) * ledSpacing) - 10, pitchBoxesRow.getY(), 40, 20);
    }
} 