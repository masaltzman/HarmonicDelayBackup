#pragma once

#include "../processor/HarmonicDelayProcessor.h"
#include <juce_gui_basics/juce_gui_basics.h>

//==============================================================================
// Component for controlling the internal clock when host clock isn't available
class InternalClockComponent : public juce::Component
{
public:
    InternalClockComponent(HarmonicDelayProcessor& processor)
        : processorRef(processor)
    {
        // Create the BPM label
        bpmLabel = std::make_unique<juce::Label>("BPM Label", "Internal BPM:");
        bpmLabel->setJustificationType(juce::Justification::centredRight);
        addAndMakeVisible(bpmLabel.get());
        
        // Create the BPM slider
        bpmSlider = std::make_unique<juce::Slider>(juce::Slider::SliderStyle::LinearHorizontal,
                                                juce::Slider::TextEntryBoxPosition::TextBoxRight);
        bpmSlider->setRange(20.0, 300.0, 1.0);
        bpmSlider->setValue(processorRef.getInternalSequencerBpm());
        bpmSlider->setTextValueSuffix(" BPM");
        bpmSlider->onValueChange = [this] {
            processorRef.setInternalSequencerBpm(bpmSlider->getValue());
        };
        addAndMakeVisible(bpmSlider.get());
        
        // Create the start/stop button
        startStopButton = std::make_unique<juce::TextButton>(processorRef.isInternalClockRunning() ? "Stop" : "Start");
        startStopButton->onClick = [this] {
            if (processorRef.isInternalClockRunning())
            {
                processorRef.stopInternalClock();
                startStopButton->setButtonText("Start");
            }
            else
            {
                processorRef.startInternalClock();
                startStopButton->setButtonText("Stop");
            }
        };
        addAndMakeVisible(startStopButton.get());
        
        // Create the master label
        clockLabel = std::make_unique<juce::Label>("Clock Label", "Internal Sequencer Clock");
        clockLabel->setJustificationType(juce::Justification::centred);
        clockLabel->setFont(juce::Font(16.0f, juce::Font::bold));
        addAndMakeVisible(clockLabel.get());
        
        // Set component size
        setSize(300, 100);
    }
    
    void resized() override
    {
        auto bounds = getLocalBounds().reduced(10);
        
        // Place the title at the top
        clockLabel->setBounds(bounds.removeFromTop(20));
        
        // Add some spacing
        bounds.removeFromTop(10);
        
        // Place the BPM label and slider
        auto bpmRow = bounds.removeFromTop(30);
        bpmLabel->setBounds(bpmRow.removeFromLeft(100));
        bpmSlider->setBounds(bpmRow);
        
        // Add spacing
        bounds.removeFromTop(10);
        
        // Place the start/stop button
        startStopButton->setBounds(bounds.withSizeKeepingCentre(100, 30));
    }
    
private:
    HarmonicDelayProcessor& processorRef;
    
    std::unique_ptr<juce::Label> clockLabel;
    std::unique_ptr<juce::Label> bpmLabel;
    std::unique_ptr<juce::Slider> bpmSlider;
    std::unique_ptr<juce::TextButton> startStopButton;
    
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(InternalClockComponent)
}; 