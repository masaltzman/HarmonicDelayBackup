#include "HarmonicDelayEditor.h"

#include "../params/Params.h"

//==============================================================================
DelayTimeComponent::DelayTimeComponent(juce::AudioProcessorValueTreeState& apvts, const juce::String& paramID)
    : apvtsRef(apvts)
    , baseTimeParamID(paramID)
{
    // Create and setup the slider
    slider = std::make_unique<juce::Slider>(juce::Slider::RotaryHorizontalVerticalDrag, 
                                          juce::Slider::TextBoxBelow);
    slider->setTextBoxStyle(juce::Slider::TextBoxBelow, false, 80, 20);
    addAndMakeVisible(slider.get());

    // Create and setup the labels
    baseTimeLabel = std::make_unique<juce::Label>("Base Time", "Base Time");
    baseTimeLabel->setJustificationType(juce::Justification::centred);
    addAndMakeVisible(baseTimeLabel.get());

    harmonicTimeLabel = std::make_unique<juce::Label>("Harmonic Time", "Harmonic Time");
    harmonicTimeLabel->setJustificationType(juce::Justification::centred);
    addAndMakeVisible(harmonicTimeLabel.get());

    // Create the attachment
    attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        apvts, paramID, *slider);

    // Start listening to both base time and pitch offset parameters
    apvtsRef.addParameterListener(baseTimeParamID, this);
    apvtsRef.addParameterListener(Params::pitchOffsetID, this);

    // Initial update of the display
    updateHarmonicTimeDisplay();
}

DelayTimeComponent::~DelayTimeComponent()
{
    apvtsRef.removeParameterListener(baseTimeParamID, this);
    apvtsRef.removeParameterListener(Params::pitchOffsetID, this);
}

void DelayTimeComponent::parameterChanged(const juce::String& parameterID, float /*newValue*/)
{
    if (parameterID == baseTimeParamID || parameterID == Params::pitchOffsetID)
    {
        updateHarmonicTimeDisplay();
    }
}

void DelayTimeComponent::updateHarmonicTimeDisplay()
{
    auto* baseTimeParam = apvtsRef.getRawParameterValue(baseTimeParamID);
    auto* pitchOffsetParam = apvtsRef.getRawParameterValue(Params::pitchOffsetID);

    if (baseTimeParam != nullptr && pitchOffsetParam != nullptr)
    {
        float baseTime = baseTimeParam->load();
        float pitchOffset = pitchOffsetParam->load();

        // Update base time display
        baseTimeLabel->setText("Base: " + formatTime(baseTime), juce::dontSendNotification);

        // Calculate and update harmonic time display
        float harmonicTime = calculateHarmonicTime(baseTime, pitchOffset);
        harmonicTimeLabel->setText("Harmonic: " + formatTime(harmonicTime), juce::dontSendNotification);
    }
}

float DelayTimeComponent::calculateHarmonicTime(float baseTime, float pitchOffset) const
{
    // Using the formula: newTime = baseTime * 2^(-pitchOffset/12)
    if (juce::approximatelyEqual(pitchOffset, 0.0f))
        return baseTime;

    float ratio = std::pow(2.0f, -pitchOffset / 12.0f);
    float modifiedTime = baseTime * ratio;

    // Clamp the delay time to min/max values
    return juce::jlimit(Params::minDelaySeconds, Params::maxDelaySeconds, modifiedTime);
}

juce::String DelayTimeComponent::formatTime(float timeInSeconds) const
{
    // Format time based on its magnitude
    if (timeInSeconds >= 1.0f)
    {
        return juce::String(timeInSeconds, 2) + " s";
    }
    else
    {
        return juce::String(timeInSeconds * 1000.0f, 1) + " ms";
    }
}

void DelayTimeComponent::resized()
{
    auto bounds = getLocalBounds();
    
    // Layout the labels at the top
    auto labelHeight = 20;
    auto labelArea = bounds.removeFromTop(labelHeight * 2);
    baseTimeLabel->setBounds(labelArea.removeFromTop(labelHeight));
    harmonicTimeLabel->setBounds(labelArea);

    // Layout the slider in the remaining space
    slider->setBounds(bounds);
}

//==============================================================================
PitchOffsetComponent::PitchOffsetComponent(juce::AudioProcessorValueTreeState& apvts)
    : apvtsRef(apvts)
{
    // Create and setup the slider
    slider = std::make_unique<juce::Slider>(juce::Slider::RotaryHorizontalVerticalDrag,
                                          juce::Slider::TextBoxBelow);
    slider->setTextBoxStyle(juce::Slider::TextBoxBelow, false, 80, 20);
    slider->setRange(-12.0, 12.0, 1.0);
    addAndMakeVisible(slider.get());

    // Create and setup the label
    label = std::make_unique<juce::Label>("Pitch Offset", "Pitch Offset");
    label->setJustificationType(juce::Justification::centred);
    addAndMakeVisible(label.get());

    // Create the attachment
    attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        apvts, Params::pitchOffsetID, *slider);

    // Start listening to scale type parameter
    apvtsRef.addParameterListener(Params::scaleTypeID, this);
    apvtsRef.addParameterListener(Params::pitchOffsetID, this);

    // Initial update of valid steps
    updatePitchSteps();
}

PitchOffsetComponent::~PitchOffsetComponent()
{
    apvtsRef.removeParameterListener(Params::scaleTypeID, this);
    apvtsRef.removeParameterListener(Params::pitchOffsetID, this);
}

void PitchOffsetComponent::parameterChanged(const juce::String& parameterID, float /*newValue*/)
{
    if (parameterID == Params::scaleTypeID || parameterID == Params::pitchOffsetID)
    {
        updatePitchSteps();
    }
}

void PitchOffsetComponent::updatePitchSteps()
{
    auto* scaleTypeParam = apvtsRef.getRawParameterValue(Params::scaleTypeID);
    if (scaleTypeParam != nullptr)
    {
        int scaleType = static_cast<int>(scaleTypeParam->load());
        auto validSteps = getValidPitchSteps(scaleType);

        // If current value isn't valid for the new scale, snap to nearest valid step
        float currentValue = static_cast<float>(slider->getValue());
        DBG ("currentValue: " + juce::String (currentValue) + " scaleType: " + juce::String (scaleType) + " isValid: " + juce::String (isValidPitchStep(static_cast<int>(currentValue), scaleType) ? "true" : "false"));
        if (!isValidPitchStep(static_cast<int>(currentValue), scaleType))
        {
            // Find the nearest valid step
            float nearestStep = validSteps[0];
            float minDistance = std::abs(currentValue - nearestStep);

            for (int step : validSteps)
            {
                float distance = std::abs(currentValue - step);
                if (distance < minDistance)
                {
                    minDistance = distance;
                    nearestStep = step;
                }
            }

            slider->setValue(nearestStep);
        }
    }
}

bool PitchOffsetComponent::isValidPitchStep(int pitchOffset, int scaleType) const
{
    auto validSteps = getValidPitchSteps(scaleType);
    DBG ("validSteps: " + juce::String (scaleType));
    for (int step : validSteps)
    {
        DBG (step);
    }
    return std::find(validSteps.begin(), validSteps.end(), pitchOffset) != validSteps.end();
}

std::vector<int> PitchOffsetComponent::getValidPitchSteps(int scaleType) const
{
    switch (scaleType)
    {
        case 0: // Chromatic
            return {-12, -11, -10, -9, -8, -7, -6, -5, -4, -3, -2, -1, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12};
        case 1: // Major
            return {-12, -10, -8, -7, -5, -3, -1, 0, 2, 4, 5, 7, 9, 11, 12};
        case 2: // Minor
            return {-12, -10, -9, -7, -5, -4, -2, 0, 2, 3, 5, 7, 8, 10, 12};
        case 3: // Major Pentatonic
            return {-12, -10, -8, -5, -3, 0, 2, 4, 7, 9, 12};
        case 4: // Minor Pentatonic
            return {-12, -10, -7, -5, -3, 0, 2, 5, 7, 9, 12};
        default:
            return {-12, -11, -10, -9, -8, -7, -6, -5, -4, -3, -2, -1, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12};
    }
}

void PitchOffsetComponent::resized()
{
    auto bounds = getLocalBounds();
    
    // Layout the label at the top
    auto labelHeight = 20;
    label->setBounds(bounds.removeFromTop(labelHeight));

    // Layout the slider in the remaining space
    slider->setBounds(bounds);
}

// //==============================================================================
// SequencerLED::SequencerLED()
// {
//     setSize(static_cast<int>(ledSize), static_cast<int>(ledSize));
// }

// void SequencerLED::paint(juce::Graphics& g)
// {
//     auto bounds = getLocalBounds().toFloat();
//     bounds = bounds.reduced(ledMargin);

//     g.setColour(isOn ? juce::Colours::red : juce::Colours::red.darker(0.5f));
//     g.fillEllipse(bounds);
// }

// void SequencerLED::setState(bool newState)
// {
//     if (isOn != newState)
//     {
//         isOn = newState;
//         repaint();
//     }
// }

//==============================================================================
HarmonicDelayEditor::HarmonicDelayEditor(HarmonicDelayProcessor& p, juce::AudioProcessorValueTreeState& apvts)
    : AudioProcessorEditor(&p), processorRef(p), apvtsRef(apvts)
{
    // Create the delay time component
    delayTimeControl = std::make_unique<DelayTimeComponent>(apvts, Params::baseTimeID);
    addAndMakeVisible(delayTimeControl.get());

    // Create the pitch offset component
    pitchOffsetControl = std::make_unique<PitchOffsetComponent>(apvts);
    addAndMakeVisible(pitchOffsetControl.get());

    // Create the pitch step sequencer
    pitchStepSequencerComponent = std::make_unique<PitchStepSequencerComponent>(apvts);
    addAndMakeVisible(pitchStepSequencerComponent.get());
    
    // Create the internal clock component
    internalClockComponent = std::make_unique<InternalClockComponent>(processorRef);
    addAndMakeVisible(internalClockComponent.get());

    // Create and setup the feedback slider
    feedbackSlider = std::make_unique<juce::Slider>(juce::Slider::RotaryHorizontalVerticalDrag,
                                                   juce::Slider::TextBoxBelow);
    feedbackSlider->setTextBoxStyle(juce::Slider::TextBoxBelow, false, 80, 20);
    addAndMakeVisible(feedbackSlider.get());
    
    feedbackLabel = std::make_unique<juce::Label>("Feedback", "Feedback");
    feedbackLabel->setJustificationType(juce::Justification::centred);
    addAndMakeVisible(feedbackLabel.get());

    // Create and setup the mix slider
    mixSlider = std::make_unique<juce::Slider>(juce::Slider::RotaryHorizontalVerticalDrag,
                                              juce::Slider::TextBoxBelow);
    mixSlider->setTextBoxStyle(juce::Slider::TextBoxBelow, false, 80, 20);
    addAndMakeVisible(mixSlider.get());
    
    mixLabel = std::make_unique<juce::Label>("Mix", "Mix");
    mixLabel->setJustificationType(juce::Justification::centred);
    addAndMakeVisible(mixLabel.get());

    // Create and setup the time ramp slider
    timeRampSlider = std::make_unique<juce::Slider>(juce::Slider::RotaryHorizontalVerticalDrag,
                                                   juce::Slider::TextBoxBelow);
    timeRampSlider->setTextBoxStyle(juce::Slider::TextBoxBelow, false, 80, 20);
    addAndMakeVisible(timeRampSlider.get());
    
    timeRampLabel = std::make_unique<juce::Label>("Time Ramp", "Time Ramp");
    timeRampLabel->setJustificationType(juce::Justification::centred);
    addAndMakeVisible(timeRampLabel.get());

    // Create and setup the scale type combo box
    scaleTypeBox = std::make_unique<juce::ComboBox>();
    scaleTypeBox->addItem("Chromatic", 1);
    scaleTypeBox->addItem("Major", 2);
    scaleTypeBox->addItem("Minor", 3);
    scaleTypeBox->addItem("Major Pentatonic", 4);
    scaleTypeBox->addItem("Minor Pentatonic", 5);
    addAndMakeVisible(scaleTypeBox.get());
    
    scaleTypeLabel = std::make_unique<juce::Label>("Scale Type", "Scale Type");
    scaleTypeLabel->setJustificationType(juce::Justification::centred);
    addAndMakeVisible(scaleTypeLabel.get());

    // Create and setup the time mode button
    timeModeButton = std::make_unique<juce::ToggleButton>("Time Mode (Seconds/Beats)");
    addAndMakeVisible(timeModeButton.get());

    // Create parameter attachments
    feedbackAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        apvts, Params::feedbackID, *feedbackSlider);
    mixAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        apvts, Params::wetDryMixID, *mixSlider);
    timeRampAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        apvts, Params::timeRampID, *timeRampSlider);
    scaleTypeAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
        apvts, Params::scaleTypeID, *scaleTypeBox);
    timeModeAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
        apvts, Params::timeModeID, *timeModeButton);

    // Setup the inspector button
    addAndMakeVisible(inspectButton);
    inspectButton.onClick = [&] {
        if (!inspector)
        {
            inspector = std::make_unique<melatonin::Inspector>(*this);
            inspector->onClose = [this]() { inspector.reset(); };
        }
        inspector->setVisible(true);
    };

    // Set the editor size
    setSize(600, 700);
}

HarmonicDelayEditor::~HarmonicDelayEditor()
{
}

void HarmonicDelayEditor::paint(juce::Graphics& g)
{
    // Fill the background
    g.fillAll(getLookAndFeel().findColour(juce::ResizableWindow::backgroundColourId));
}

void HarmonicDelayEditor::resized()
{
    auto bounds = getLocalBounds().reduced(20);
    
    // Top section for mode and scale
    auto topSection = bounds.removeFromTop(60);
    timeModeButton->setBounds(topSection.removeFromLeft(200));
    
    auto scaleArea = topSection.removeFromRight(200);
    scaleTypeLabel->setBounds(scaleArea.removeFromTop(20));
    scaleTypeBox->setBounds(scaleArea);

    // Middle section for delay time and pitch
    auto middleSection = bounds.removeFromTop(200);
    auto delayArea = middleSection.removeFromLeft(middleSection.getWidth() / 2);
    auto pitchArea = middleSection;

    delayTimeControl->setBounds(delayArea.reduced(10));
    pitchOffsetControl->setBounds(pitchArea.reduced(10));

    // Bottom section for feedback, mix, and ramp
    auto bottomSection = bounds.removeFromTop(100);
    auto sliderWidth = bottomSection.getWidth() / 3;

    auto feedbackArea = bottomSection.removeFromLeft(sliderWidth);
    feedbackLabel->setBounds(feedbackArea.removeFromTop(20));
    feedbackSlider->setBounds(feedbackArea.reduced(5));

    auto mixArea = bottomSection.removeFromLeft(sliderWidth);
    mixLabel->setBounds(mixArea.removeFromTop(20));
    mixSlider->setBounds(mixArea.reduced(5));

    auto rampArea = bottomSection;
    timeRampLabel->setBounds(rampArea.removeFromTop(20));
    timeRampSlider->setBounds(rampArea.reduced(5));

    // Sequencer section at the bottom
    auto sequencerSection = bounds.removeFromTop(150);
    pitchStepSequencerComponent->setBounds(sequencerSection);
    
    // Internal clock section
    auto internalClockSection = bounds.removeFromTop(100);
    internalClockComponent->setBounds(internalClockSection);

    // Place the inspect button at the bottom right
    inspectButton.setBounds(getWidth() - 120, getHeight() - 40, 100, 30);
}
