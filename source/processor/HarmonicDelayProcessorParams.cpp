#include "HarmonicDelayProcessor.h"
#include "../params/Params.h"


//==============================================================================
juce::AudioProcessorValueTreeState::ParameterLayout HarmonicDelayProcessor::createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    const int parameterVersionHint = 1;

    // Base delay Time in seconds
    // Use a standard range without skewing for more predictable behavior
    auto baseTime = std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID (Params::baseTimeID,
            parameterVersionHint),
        "Base Time",
        juce::NormalisableRange<float> (Params::minDelaySeconds, Params::maxDelaySeconds),
        defaultBaseTime,
        juce::AudioParameterFloatAttributes().withLabel ("s"));

    // Pitch Offset (-12 to +12 semitones)
    auto pitchOffset = std::make_unique<juce::AudioParameterInt> (
        juce::ParameterID (Params::pitchOffsetID,
            parameterVersionHint),
        "Pitch Offset",
        -12,
        12,
        0);

    // Scale Type
    auto scaleType = std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID (Params::scaleTypeID, parameterVersionHint),
        "Scale",
        juce::StringArray {
            "Chromatic",
            "Major",
            "Minor",
            "Major Pentatonic",
            "Minor Pentatonic" },
        0);

    // Time Mode (Seconds vs Beat Division)
    auto timeMode = std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID (Params::timeModeID, parameterVersionHint), "Time Mode",
        false); // false = seconds, true = beat divisions

    // Feedback (0-95%)
    auto feedback = std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID (
            Params::feedbackID,
            parameterVersionHint),
        "Feedback",
        juce::NormalisableRange<float> (
            0.0f, 0.95f),
        defaultFeedback,
        juce::AudioParameterFloatAttributes().withLabel ("%"));

    // Wet/Dry Mix (0-100%)
    auto wetDryMix = std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID (Params::wetDryMixID, parameterVersionHint),
        "Mix",
        juce::NormalisableRange<float> (0.0f, 1.0f),
        defaultWetDry,
        juce::AudioParameterFloatAttributes().withLabel ("%"));

    // Time Ramp (smoothing time)
    auto timeRamp = std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID (Params::timeRampID, parameterVersionHint),
        "Time Ramp",
        juce::NormalisableRange<float> (0.01f, 1.0f, 0.01f),
        defaultTimeRamp,
        juce::AudioParameterFloatAttributes().withLabel ("s"));

    // Step Duration
    auto stepDuration = std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID (Params::stepDurationID, parameterVersionHint),
        "Step Duration",
        Params::stepDurationNames,
        static_cast<int> (Params::StepDuration::QuarterNote));

    // Sequencer Active
    auto sequencerActive = std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID (Params::sequencerActiveID, parameterVersionHint),
        "Sequencer Active",
        true); // Default to active

    // Freeze parameter
    auto freeze = std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID (Params::freezeID, parameterVersionHint),
        "Freeze",
        false); // Default to not frozen

    layout.add (std::move (baseTime),
        std::move (pitchOffset),
        std::move (scaleType),
        std::move (timeMode),
        std::move (feedback),
        std::move (wetDryMix),
        std::move (timeRamp),
        std::move (stepDuration),
        std::move (sequencerActive),
        std::move (freeze));

    return layout;
}

int HarmonicDelayProcessor::getNumPrograms()
{
    return 1; // NB: some hosts don't cope very well if you tell them there are 0 programs,
        // so this should be at least 1, even if you're not really implementing programs.
}

int HarmonicDelayProcessor::getCurrentProgram()
{
    return 0;
}

void HarmonicDelayProcessor::setCurrentProgram (int index)
{
    juce::ignoreUnused (index);
}

const juce::String HarmonicDelayProcessor::getProgramName (int index)
{
    juce::ignoreUnused (index);
    return {};
}

void HarmonicDelayProcessor::changeProgramName (int index, const juce::String& newName)
{
    juce::ignoreUnused (index, newName);
}


//==============================================================================
void HarmonicDelayProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();

    // Create a ValueTree to store the delay steps
    juce::ValueTree stepsTree("delaySteps");
    
    // Add each step as a child element with its value
    int stepIndex = 0;
    for (auto value : pitchStepSequencer_.getSteps())
    {
        juce::ValueTree stepTree("step");
        stepTree.setProperty("index", stepIndex++, nullptr);
        stepTree.setProperty("value", value, nullptr);
        stepsTree.addChild(stepTree, -1, nullptr);
    }
    // Add the steps tree to the state
    state.removeChild(state.getChildWithName("delaySteps"), nullptr);
    state.addChild(stepsTree, -1, nullptr);
    
    DBG ("SAVED state: " << state.toXmlString());
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    copyXmlToBinary (*xml, destData);
}

void HarmonicDelayProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xmlState (getXmlFromBinary (data, sizeInBytes));
    if (xmlState != nullptr)
    {
        juce::ValueTree state = juce::ValueTree::fromXml (*xmlState);
        
        // Find the delaySteps child tree
        juce::ValueTree stepsTree = state.getChildWithName("delaySteps");
        if (stepsTree.isValid())
        {
            std::array<float, 16> steps{};
            
            // Iterate through step children and extract values
            for (int i = 0; i < stepsTree.getNumChildren(); ++i)
            {
                juce::ValueTree stepTree = stepsTree.getChild(i);
                int index = stepTree["index"];
                float value = stepTree["value"];
                
                if (index >= 0 && index < 16)
                {
                    steps[index] = value;
                    DBG("setStateInfo step " << index << ": " << value);
                }
            }
            
            pitchStepSequencer_.setSteps(steps);
            
            // Signal that the steps have been restored
            // pitchStepsRestored_.store(true);
        }
        DBG ("RESTORED state: " << state.toXmlString());
        state.removeChild(state.getChildWithName("delaySteps"), nullptr);
        apvts.replaceState(state);
    }
}
