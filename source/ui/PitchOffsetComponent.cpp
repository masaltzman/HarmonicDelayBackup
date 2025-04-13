#include "PitchOffsetComponent.h"
#include "../params/Params.h"
#include "../processor/PluginContext.h"
//==============================================================================
PitchOffsetComponent::PitchOffsetComponent(PluginContext& pluginContext)
    : pluginContext(pluginContext)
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
        pluginContext.getAPVTS(), Params::pitchOffsetID, *slider);

    // Start listening to scale type parameter
    pluginContext.getAPVTS().addParameterListener(Params::scaleTypeID, this);
    pluginContext.getAPVTS().addParameterListener(Params::pitchOffsetID, this);

    // Initial update of valid steps
    updatePitchSteps();
}

PitchOffsetComponent::~PitchOffsetComponent()
{
    pluginContext.getAPVTS().removeParameterListener(Params::scaleTypeID, this);
    pluginContext.getAPVTS().removeParameterListener(Params::pitchOffsetID, this);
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
    auto* scaleTypeParam = pluginContext.getAPVTS().getRawParameterValue(Params::scaleTypeID);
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