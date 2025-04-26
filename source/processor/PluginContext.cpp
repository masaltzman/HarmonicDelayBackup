#include "PluginContext.h"

PluginContext::PluginContext(juce::AudioProcessorValueTreeState& apvtsRef, CurrentStepProvider currentStepProvider, StepsProvider stepsProvider)
    : apvts_(apvtsRef),
      currentStepProvider_(currentStepProvider),
      stepsProvider_(stepsProvider)
{
    // Initialize with reference to APVTS
} 