#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "ProcessorStateProviders.h"

class PluginContext
{
public:
    PluginContext(juce::AudioProcessorValueTreeState& apvts, CurrentStepProvider currentStepProvider);
    ~PluginContext() = default;
    
    // Accessor for APVTS
    juce::AudioProcessorValueTreeState& getAPVTS() { return apvts; }
    const juce::AudioProcessorValueTreeState& getAPVTS() const { return apvts; }
    
    CurrentStepProvider getCurrentStepProvider() const { return currentStepProvider; }
    
private:
    juce::AudioProcessorValueTreeState& apvts;
    CurrentStepProvider currentStepProvider;
}; 