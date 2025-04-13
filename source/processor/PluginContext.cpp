#include "PluginContext.h"

PluginContext::PluginContext(juce::AudioProcessorValueTreeState& apvtsRef, CurrentStepProvider currentStepProvider)
    : apvts_(apvtsRef),
      currentStepProvider_(currentStepProvider)
{
    // Initialize with reference to APVTS
} 