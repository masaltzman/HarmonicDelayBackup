#include "HarmonicDelayProcessor.h"
#include "../params/Params.h"
#include "../ui/HarmonicDelayEditor.h"
#include "../utils/BeatDivisionCalculator.h"
#include "DelayBuffer.h"
#include "PitchStepSequencer.h"
#include "../utils/OSLog.h"

const juce::String HarmonicDelayProcessor::getName() const
{
    return JucePlugin_Name;
}

bool HarmonicDelayProcessor::acceptsMidi() const
{
#if JucePlugin_WantsMidiInput
    return true;
#else
    return false;
#endif
}

bool HarmonicDelayProcessor::producesMidi() const
{
#if JucePlugin_ProducesMidiOutput
    return true;
#else
    return false;
#endif
}

bool HarmonicDelayProcessor::isMidiEffect() const
{
#if JucePlugin_IsMidiEffect
    return true;
#else
    return false;
#endif
}


//==============================================================================
bool HarmonicDelayProcessor::hasEditor() const
{
    return true; // (change this to false if you choose to not supply an editor)
}

juce::AudioProcessorEditor* HarmonicDelayProcessor::createEditor()
{
    return new HarmonicDelayEditor (*this, pluginContext);
}

//==============================================================================
// This creates new instances of the plugin..
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new HarmonicDelayProcessor();
}
