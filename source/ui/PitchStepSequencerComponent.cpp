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

    // Create sequencer active toggle
    sequencerActiveToggle_ = std::make_unique<juce::ToggleButton>("Active");
    addAndMakeVisible(sequencerActiveToggle_.get());

    // Create attachment for the toggle
    sequencerActiveAttachment_ = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
        pluginContext_.getAPVTS(), Params::sequencerActiveID, *sequencerActiveToggle_);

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
    
    updateUIFromProcessorState(); // Initialize UI with current processor state

    // Start the timer to update the LED display at approximately 15 fps
    startTimerHz(15);
}

PitchStepSequencerComponent::~PitchStepSequencerComponent()
{
    // Stop the timer
    stopTimer();
}

void PitchStepSequencerComponent::updateUIFromProcessorState()
{
    // Get the steps from the provider
    auto stepsProvider = pluginContext_.getStepsProvider();
    if (!stepsProvider) 
    {
        DBG("PitchStepSequencerComponent::updateUIFromProcessorState - stepsProvider is null");
        return; 
    }

    auto steps = stepsProvider();
    
    // Update each pitch step box
    for (size_t i = 0; i < steps.size() && i < pitchStepBoxes.size(); ++i)
    {
        // Convert pitch value to combobox index (pitch range is -12 to 12, index range is 0 to 24)
        // Pitch value 0.0f corresponds to index 12.
        int comboBoxIndex = static_cast<int>(std::round(steps[i])) + 12; 
        
        if (pitchStepBoxes[i])
        {
            // setSelectedItemIndex expects 0-based index.
            pitchStepBoxes[i]->setSelectedItemIndex(comboBoxIndex);
            DBG ("Restoring UI step " << i << ": value " << steps[i] << " -> comboBoxIndex: " << comboBoxIndex);
        }
    }
}

void PitchStepSequencerComponent::timerCallback()
{
    // Get the current step from the provider
    auto currentStepProvider = pluginContext_.getCurrentStepProvider();
    if (!currentStepProvider) 
    {
        // DBG("PitchStepSequencerComponent::timerCallback - currentStepProvider is null"); // Optional: for debugging
        return; 
    }
    int step = currentStepProvider();
    
    // Only update the LEDs if the step has changed
    if (step != currentStep_)
    {
        // Turn off the previous active LED if valid
        if (currentStep_ >= 0 && currentStep_ < static_cast<int>(sequencerLEDs.size()))
        {
            if (sequencerLEDs[currentStep_])
                sequencerLEDs[currentStep_]->setState(false);
        }
        
        // Update the current step
        currentStep_ = step;
        
        // Turn on the current active LED if valid
        if (currentStep_ >= 0 && currentStep_ < static_cast<int>(sequencerLEDs.size()))
        {
            if (sequencerLEDs[currentStep_])
                sequencerLEDs[currentStep_]->setState(true);
        }
    }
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
    
    // Row 1: Sequencer label and toggle
    auto labelRow = bounds.removeFromTop(30);
    int toggleWidth = 80;
    sequencerLabel->setBounds(labelRow.withTrimmedRight(toggleWidth));
    sequencerActiveToggle_->setBounds(labelRow.removeFromRight(toggleWidth));
    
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