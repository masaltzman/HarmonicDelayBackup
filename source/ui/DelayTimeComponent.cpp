#include "DelayTimeComponent.h"
#include "../params/Params.h"
//==============================================================================
// Implementation

DelayTimeComponent::DelayTimeComponent(PluginContext& pluginContext, const juce::String& paramID)
    : pluginContext_(pluginContext)
    , baseTimeParamID_(paramID)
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
        pluginContext.getAPVTS(), paramID, *slider);

    // Start listening to both base time and pitch offset parameters
    pluginContext.getAPVTS().addParameterListener(baseTimeParamID_, this);
    pluginContext.getAPVTS().addParameterListener(Params::pitchOffsetID, this);

    // Initial update of the display
    updateHarmonicTimeDisplay();
}

DelayTimeComponent::~DelayTimeComponent()
{
    pluginContext_.getAPVTS().removeParameterListener(baseTimeParamID_, this);
    pluginContext_.getAPVTS().removeParameterListener(Params::pitchOffsetID, this);
}

void DelayTimeComponent::parameterChanged(const juce::String& parameterID, float /*newValue*/)
{
    if (parameterID == baseTimeParamID_ || parameterID == Params::pitchOffsetID)
    {
        updateHarmonicTimeDisplay();
    }
}

void DelayTimeComponent::updateHarmonicTimeDisplay()
{
    auto* baseTimeParam = pluginContext_.getAPVTS().getRawParameterValue(baseTimeParamID_);
    auto* pitchOffsetParam = pluginContext_.getAPVTS().getRawParameterValue(Params::pitchOffsetID);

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