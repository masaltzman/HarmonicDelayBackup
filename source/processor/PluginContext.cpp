#include "PluginContext.h"

PluginContext::PluginContext(juce::AudioProcessorValueTreeState& apvtsRef, CurrentStepProvider currentStepProvider)
    : apvts(apvtsRef),
      currentStepProvider(currentStepProvider)
{
    // Initialize with reference to APVTS
} 