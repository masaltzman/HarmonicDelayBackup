#include "PitchStepSequencer.h"
#include "../params/Params.h"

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
PitchStepSequencer::PitchStepSequencer()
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
    for (int i = 0; i < 16; ++i)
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
    for (auto& box : pitchStepBoxes)
    {
        juce::StringArray pitchChoices;
        for (int i = -12; i <= 12; ++i)
        {
            pitchChoices.add(juce::String(i));
        }
        box = std::make_unique<PitchStepSelector>(pitchChoices, [](int choice) {
            // TODO: Handle pitch selection change
        });
        addAndMakeVisible(box.get());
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
}

void PitchStepSequencer::resized()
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
    
    for (int i = 0; i < 16; ++i)
    {
        stepNumberLabels[i]->setBounds(startX + (i * ledSpacing), stepNumbersRow.getY(), 30, 20);
    }
    
    // Row 4: LEDs
    auto ledsRow = bounds.removeFromTop(40);
    for (int i = 0; i < 16; ++i)
    {
        sequencerLEDs[i]->setBounds(startX + (i * ledSpacing), ledsRow.getY(), 20, 20);
    }
    
    // Row 5: Pitch offset combo boxes
    auto pitchBoxesRow = bounds.removeFromTop(40);
    for (int i = 0; i < 16; ++i)
    {
        pitchStepBoxes[i]->setBounds(startX + (i * ledSpacing) - 10, pitchBoxesRow.getY(), 40, 20);
    }
} 