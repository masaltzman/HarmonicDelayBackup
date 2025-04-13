#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "ProcessorStateProviders.h"

class PluginContext
{
public:
    PluginContext(juce::AudioProcessorValueTreeState& apvts, CurrentStepProvider currentStepProvider);
    ~PluginContext() = default;
    
    // Accessor for APVTS
    juce::AudioProcessorValueTreeState& getAPVTS() { return apvts_; }
    const juce::AudioProcessorValueTreeState& getAPVTS() const { return apvts_; }
    
    CurrentStepProvider getCurrentStepProvider() const { return currentStepProvider_; }
    
private:
    juce::AudioProcessorValueTreeState& apvts_; 
    CurrentStepProvider currentStepProvider_;
}; 