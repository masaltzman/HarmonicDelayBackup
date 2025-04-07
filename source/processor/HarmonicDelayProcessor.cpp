#include "HarmonicDelayProcessor.h"
#include "DelayBuffer.h"
#include "../ui/HarmonicDelayEditor.h"

namespace
{
    // Parameter IDs
    const juce::String baseTimeID = "baseTime";
    const juce::String pitchOffsetID = "pitchOffset";
    const juce::String scaleTypeID = "scaleType";
    const juce::String timeModeID = "timeMode";
    const juce::String feedbackID = "feedback";
    const juce::String wetDryMixID = "wetDryMix";
    const juce::String timeRampID = "timeRamp";
    
    // Default values
    constexpr float defaultBaseTime = 0.2f;  // 200ms
    constexpr float defaultFeedback = 0.0f;
    constexpr float defaultWetDry = 0.5f;    // 50/50
    constexpr float defaultTimeRamp = 0.25f; // 250ms
    
    // Limits
    constexpr float minDelayMs = 10.0f;
    constexpr float maxDelaySeconds = 8.0f;
}

//==============================================================================
juce::AudioProcessorValueTreeState::ParameterLayout HarmonicDelayProcessor::createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    
    const int parameterVersionHint = 1;

    // Base Time (in seconds or beat divisions)
    // Use a standard range without skewing for more predictable behavior
    auto baseTime = std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID(baseTimeID, parameterVersionHint), "Base Time",
        juce::NormalisableRange<float>(minDelayMs * 0.001f, maxDelaySeconds),
        defaultBaseTime,
        juce::AudioParameterFloatAttributes().withLabel("s"));
    
    // Pitch Offset (-12 to +12 semitones)
    auto pitchOffset = std::make_unique<juce::AudioParameterInt>(
        juce::ParameterID(pitchOffsetID, parameterVersionHint), "Pitch Offset",
        -12, 12, 0);
    
    // Scale Type
    auto scaleType = std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID(scaleTypeID, parameterVersionHint), "Scale",
        juce::StringArray { "Chromatic", "Major", "Minor", "Major Pentatonic", "Minor Pentatonic" },
        0);
    
    // Time Mode (Seconds vs Beat Division)
    auto timeMode = std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID(timeModeID, parameterVersionHint), "Time Mode",
        false); // false = seconds, true = beat divisions
    
    // Feedback (0-95%)
    auto feedback = std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID(feedbackID, parameterVersionHint), "Feedback",
        juce::NormalisableRange<float>(0.0f, 0.95f),
        defaultFeedback,
        juce::AudioParameterFloatAttributes().withLabel("%"));
    
    // Wet/Dry Mix (0-100%)
    auto wetDryMix = std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID(wetDryMixID, parameterVersionHint), "Mix",
        juce::NormalisableRange<float>(0.0f, 1.0f),
        defaultWetDry,
        juce::AudioParameterFloatAttributes().withLabel("%"));
    
    // Time Ramp (smoothing time)
    auto timeRamp = std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID(timeRampID, parameterVersionHint), "Time Ramp",
        juce::NormalisableRange<float>(0.01f, 1.0f, 0.01f),
        defaultTimeRamp,
        juce::AudioParameterFloatAttributes().withLabel("s"));
    
    layout.add(std::move(baseTime),
              std::move(pitchOffset),
              std::move(scaleType),
              std::move(timeMode),
              std::move(feedback),
              std::move(wetDryMix),
              std::move(timeRamp));
    
    return layout;
}

HarmonicDelayProcessor::HarmonicDelayProcessor()
    : AudioProcessor(BusesProperties()
                    .withInput("Input", juce::AudioChannelSet::stereo(), true)
                    .withOutput("Output", juce::AudioChannelSet::stereo(), true))
    , apvts(*this, nullptr, "Parameters", createParameterLayout())
{
    // Initialize with nullptr buffer
    delayBufferSource.set(nullptr);
}

HarmonicDelayProcessor::~HarmonicDelayProcessor()
{
    delayBufferSource.cleanse();
}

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

double HarmonicDelayProcessor::getTailLengthSeconds() const
{
    auto* baseTimeParam = apvts.getRawParameterValue(baseTimeID);
    auto* feedbackParam = apvts.getRawParameterValue(feedbackID);
    
    if (baseTimeParam == nullptr || feedbackParam == nullptr)
        return 0.0;
    
    float baseTime = baseTimeParam->load();
    float feedback = feedbackParam->load();
    
    // Calculate the base delay time in seconds
    float delayTime = calculateDelayTimeSeconds();
    
    // Apply pitch modifications if necessary
    delayTime = calculatePitchModifiedDelay(delayTime);
    
    // If no feedback, just return delay time
    if (feedback < 0.01f)
        return delayTime;
    
    // With feedback, estimate the decay time based on feedback amount
    // Each repeat is multiplied by the feedback ratio, and we consider
    // the tail "done" when it falls below -60dB (0.001)
    // Formula: delay * (1 + feedback + feedback^2 + ... + feedback^n)
    // where feedback^n < 0.001
    
    // Estimate the number of repeats to reach -60dB
    // log(0.001) / log(feedback)
    const double repeatsTo60dB = feedback > 0.01f ? 
                                 std::log(0.001) / std::log(feedback) : 
                                 0.0;
    
    // Total decay time is approximately delay time * number of repeats
    return delayTime * repeatsTo60dB;
}

int HarmonicDelayProcessor::getNumPrograms()
{
    return 1;   // NB: some hosts don't cope very well if you tell them there are 0 programs,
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
void HarmonicDelayProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    currentSampleRate = sampleRate;
    
    // Create processing spec for delay line
    juce::dsp::ProcessSpec spec;
    spec.sampleRate = sampleRate;
    spec.maximumBlockSize = samplesPerBlock;
    spec.numChannels = 2; // Stereo for now
    
    // Create and prepare new delay buffer
    auto newBuffer = std::make_unique<DelayBuffer>();
    newBuffer->prepare(spec, maxDelaySeconds);
    
    // Update the source and clean old buffers
    delayBufferSource.set(std::move(newBuffer));
    delayBufferSource.cleanse();
    
    // Initialize smoothed value with the correct ramp time from parameters
    auto* timeRampParam = apvts.getRawParameterValue(timeRampID);
    float initialRampTime = timeRampParam != nullptr ? timeRampParam->load() : defaultTimeRamp;
    smoothedDelayTime.reset(sampleRate, initialRampTime);
    
    // Initialize with the current delay time to avoid initial ramp
    float initialDelayTime = calculateDelayTimeSeconds();
    initialDelayTime = calculatePitchModifiedDelay(initialDelayTime);
    smoothedDelayTime.setCurrentAndTargetValue(initialDelayTime);
    
    smoothedValuesForBlock.resize(samplesPerBlock);
}

void HarmonicDelayProcessor::releaseResources()
{
    // Set buffer to nullptr and clean up
    delayBufferSource.set(nullptr);
    delayBufferSource.cleanse();
}

bool HarmonicDelayProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
  #if JucePlugin_IsMidiEffect
    juce::ignoreUnused (layouts);
    return true;
  #else
    // This is the place where you check if the layout is supported.
    // In this template code we only support mono or stereo.
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::mono()
     && layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;

    // This checks if the input layout matches the output layout
   #if ! JucePlugin_IsSynth
    if (layouts.getMainOutputChannelSet() != layouts.getMainInputChannelSet())
        return false;
   #endif

    return true;
  #endif
}

// Helper methods
float HarmonicDelayProcessor::calculateDelayTimeSeconds() const
{
    auto* baseTimeParam = apvts.getRawParameterValue(baseTimeID);
    auto* timeModeParam = apvts.getRawParameterValue(timeModeID);
    
    if (baseTimeParam == nullptr || timeModeParam == nullptr)
        return defaultBaseTime;
    
    float baseTime = baseTimeParam->load();
    bool isBeatMode = timeModeParam->load() > 0.5f;
    
    if (!isBeatMode)
    {
        // Direct time mode - use the parameter value (in seconds)
        return baseTime;
    }
    else
    {
        // Beat division mode - calculate from current BPM
        auto hostBpm = getPlayHead() != nullptr ? getPlayHead()->getPosition()->getBpm() : 120.0;
        
        if (!hostBpm.hasValue())
            hostBpm = 120.0;
        
        // Map the normalized parameter value to beat divisions
        // For now, using a simple mapping where 0.25 = quarter note
        double quarterNoteTimeSeconds = 60.0 / *hostBpm;
        
        // Simple beat mapping for now
        // This will be expanded in the beat division system stage
        double beatMultiplier = 1.0;
        
        if (baseTime <= 0.125f)        // 1/8 note
            beatMultiplier = 0.5;
        else if (baseTime <= 0.25f)    // 1/4 note
            beatMultiplier = 1.0;      
        else if (baseTime <= 0.5f)     // 1/2 note
            beatMultiplier = 2.0;
        else if (baseTime <= 0.75f)    // 3/4 note (dotted half)
            beatMultiplier = 3.0;      
        else                           // whole note
            beatMultiplier = 4.0;
            
        return static_cast<float>(quarterNoteTimeSeconds * beatMultiplier);
    }
}

float HarmonicDelayProcessor::calculatePitchModifiedDelay(float baseTimeSeconds) const
{
    auto* pitchOffsetParam = apvts.getRawParameterValue(pitchOffsetID);
    
    if (pitchOffsetParam == nullptr)
        return baseTimeSeconds;
    
    int pitchOffset = static_cast<int>(pitchOffsetParam->load());
    
    // Calculate pitch-modified delay time
    // Using the formula: newTime = baseTime * 2^(-pitchOffset/12)
    if (pitchOffset == 0)
        return baseTimeSeconds;
    
    float ratio = std::pow(2.0f, -pitchOffset / 12.0f);
    float modifiedTime = baseTimeSeconds * ratio;
    
    // Clamp the delay time to min/max values
    return juce::jlimit(minDelayMs * 0.001f, maxDelaySeconds, modifiedTime);
}

void HarmonicDelayProcessor::updateSmoothedValues()
{
    // Calculate the target delay time
    float baseTime = calculateDelayTimeSeconds();
    float targetDelayTime = calculatePitchModifiedDelay(baseTime);
    
    // Get the current ramp time from parameters
    auto* timeRampParam = apvts.getRawParameterValue(timeRampID);
    float currentRampTime = timeRampParam != nullptr ? timeRampParam->load() : defaultTimeRamp;
    
    // Check if the ramp time has changed
    if (std::abs(currentRampTime - lastRampTime) > 0.001f)
    {
        double currentSampleRateValue = currentSampleRate.load();
        smoothedDelayTime.reset(currentSampleRateValue, currentRampTime);
        lastRampTime = currentRampTime;
        std::cout << "Smoother reset with ramp time: " << currentRampTime << std::endl;
    }
    
    // Update the smoothed value target - this will cause the value to ramp
    smoothedDelayTime.setTargetValue(targetDelayTime);
}

void HarmonicDelayProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ignoreUnused(midiMessages);

    juce::ScopedNoDenormals noDenormals;
    auto totalNumInputChannels = getTotalNumInputChannels();
    auto totalNumOutputChannels = getTotalNumOutputChannels();

    // Clear any unused output channels
    for (auto i = totalNumInputChannels; i < totalNumOutputChannels; ++i)
        buffer.clear(i, 0, buffer.getNumSamples());

    // Get the delay buffer snapshot
    auto delayBufferReadPtr = delayBufferSource.get();
    if (!delayBufferReadPtr)
        return; // Early return if buffer not initialized
    
    // Update smoothed values for this block
    updateSmoothedValues();
    
    // Get feedback parameter
    auto* feedbackParam = apvts.getRawParameterValue(feedbackID);
    float feedback = feedbackParam != nullptr ? feedbackParam->load() : defaultFeedback;
    
    // Get wet/dry mix parameter
    auto* wetDryParam = apvts.getRawParameterValue(wetDryMixID);
    float wetDry = wetDryParam != nullptr ? wetDryParam->load() : defaultWetDry;
    
    // Pre-calculate all smoothed values for this block
    auto numSamples = buffer.getNumSamples();
    smoothedValuesForBlock.resize(numSamples);
    
    for (int i = 0; i < numSamples; ++i)
    {
        smoothedValuesForBlock[i] = smoothedDelayTime.getNextValue();
    }
    
    auto currentSampleRateValue = currentSampleRate.load();
    
    // Debug the parameters if needed
    if (buffer.getNumSamples() > 0)
    {
        std::cout << "Processing with delay=" << smoothedValuesForBlock[0] << "s, "
                  << "wet/dry=" << wetDry << ", feedback=" << feedback 
                  << std::endl;
    }
    
    // Simple, straightforward processing - DelayLine handles the pointers internally
    for (int channel = 0; channel < totalNumInputChannels; ++channel)
    {
        auto* channelData = buffer.getWritePointer(channel);
        
        for (int i = 0; i < numSamples; ++i)
        {
            // Get the current dry sample
            float drySample = channelData[i];
            
            // Calculate delay time in samples
            float delaySamples = smoothedValuesForBlock[i] * currentSampleRateValue;
            delaySamples = std::max(1.0f, delaySamples); // Ensure valid delay
            
            // Get the delayed sample
            float delayedSample = delayBufferReadPtr->popSample(channel, delaySamples);
            
            // Create new sample with feedback added
            float inputWithFeedback = drySample + (delayedSample * feedback);
            
            // Push the new sample to the delay line
            delayBufferReadPtr->pushSample(channel, inputWithFeedback);
            
            // Mix dry and wet signal for output
            channelData[i] = (drySample * (1.0f - wetDry)) + (delayedSample * wetDry);
        }
    }
}

//==============================================================================
bool HarmonicDelayProcessor::hasEditor() const
{
    return true; // (change this to false if you choose to not supply an editor)
}

juce::AudioProcessorEditor* HarmonicDelayProcessor::createEditor()
{
    return new HarmonicDelayEditor (*this, apvts);
}

//==============================================================================
void HarmonicDelayProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    copyXmlToBinary(*xml, destData);
}

void HarmonicDelayProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xmlState(getXmlFromBinary(data, sizeInBytes));
    if (xmlState != nullptr)
        apvts.replaceState(juce::ValueTree::fromXml(*xmlState));
}

//==============================================================================
// This creates new instances of the plugin..
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new HarmonicDelayProcessor();
}
