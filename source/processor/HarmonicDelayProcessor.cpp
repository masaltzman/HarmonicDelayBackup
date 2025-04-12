#include "HarmonicDelayProcessor.h"
#include "../params/Params.h"
#include "../ui/HarmonicDelayEditor.h"
#include "../utils/BeatDivisionCalculator.h"
#include "DelayBuffer.h"
#include "PitchStepSequencer.h"
#include "../utils/OSLog.h"

namespace
{

    // Default values
    constexpr float defaultBaseTime = 0.2f; // 200ms
    constexpr float defaultFeedback = 0.0f;
    constexpr float defaultWetDry = 0.5f; // 50/50
    constexpr float defaultTimeRamp = 0.25f; // 250ms

}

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

    layout.add (std::move (baseTime),
        std::move (pitchOffset),
        std::move (scaleType),
        std::move (timeMode),
        std::move (feedback),
        std::move (wetDryMix),
        std::move (timeRamp),
        std::move (stepDuration));

    return layout;
}

HarmonicDelayProcessor::HarmonicDelayProcessor()
    : AudioProcessor (BusesProperties()
              .withInput ("Input", juce::AudioChannelSet::stereo(), true)
              .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "Parameters", createParameterLayout())
{
    // Initialize with nullptr buffer
    delayBufferSource.set (nullptr);
    
    // Initialize step sequencer
    pendingSteps.fill(0.0f);
    pitchStepSequencer_.initializeSteps();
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
    auto* baseTimeParam = apvts.getRawParameterValue (Params::baseTimeID);
    auto* feedbackParam = apvts.getRawParameterValue (Params::feedbackID);

    if (baseTimeParam == nullptr || feedbackParam == nullptr)
        return 0.0;

    float feedback = feedbackParam->load();

    // Calculate the base delay time in seconds
    float delayTime = calculateDelayTimeSeconds (getPlayHead());

    // Apply pitch modifications if necessary
    delayTime = calculatePitchModifiedDelay (delayTime);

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
    const double repeatsTo60dB = feedback > 0.01f ? std::log (0.001) / std::log (feedback) : 0.0;

    // Total decay time is approximately delay time * number of repeats
    return delayTime * repeatsTo60dB;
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
void HarmonicDelayProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    currentSampleRate = sampleRate;

    // Create processing spec for delay line
    juce::dsp::ProcessSpec spec;
    spec.sampleRate = sampleRate;
    spec.maximumBlockSize = static_cast<unsigned int> (samplesPerBlock);
    spec.numChannels = 2; // Stereo for now

    // Create and prepare new delay buffer
    auto newBuffer = std::make_unique<DelayBuffer>();
    newBuffer->prepare (spec, Params::maxDelaySeconds);

    // Update the source and clean old buffers
    delayBufferSource.set (std::move (newBuffer));
    delayBufferSource.cleanse();

    // Initialize smoothed value with the correct ramp time from parameters
    auto* timeRampParam = apvts.getRawParameterValue (Params::timeRampID);
    float initialRampTime = timeRampParam != nullptr ? timeRampParam->load() : defaultTimeRamp;
    smoothedDelayTime.reset (sampleRate, initialRampTime);

    // Initialize with the current delay time to avoid initial ramp
    float initialDelayTime = calculateDelayTimeSeconds (getPlayHead());
    initialDelayTime = calculatePitchModifiedDelay (initialDelayTime);
    smoothedDelayTime.setCurrentAndTargetValue (initialDelayTime);

    smoothedValuesForBlock.resize (static_cast<size_t> (samplesPerBlock * 8));
}

void HarmonicDelayProcessor::releaseResources()
{
    // Set buffer to nullptr and clean up
    delayBufferSource.set (nullptr);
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
    #if !JucePlugin_IsSynth
    if (layouts.getMainOutputChannelSet() != layouts.getMainInputChannelSet())
        return false;
    #endif

    return true;
#endif
}

// Helper methods
float HarmonicDelayProcessor::calculateDelayTimeSeconds (juce::AudioPlayHead* jucePlayHead) const
{
    auto* baseTimeParam = apvts.getRawParameterValue (Params::baseTimeID);
    auto* timeModeParam = apvts.getRawParameterValue (Params::timeModeID);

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
        // Beat division mode - map baseTime from [0.01, 8.0] to [0.0, 1.0] for the calculator
        // This allows the parameter to maintain its native range while properly mapping to beat divisions
        float normalizedValue = juce::jmap (baseTime, Params::minDelaySeconds, Params::maxDelaySeconds, 0.0f, 1.0f);
        normalizedValue = juce::jlimit (0.0f, 1.0f, normalizedValue);

        // Get tempo and time signature from host
        auto positionInfoOpt = BeatDivisionCalculator::getPositionInfo (jucePlayHead);
        double bpm = 120.0;
        double timeSigNum = 4.0; // Default to 4 if we can't get a real signature

        if (positionInfoOpt.hasValue())
        {
            auto info = *positionInfoOpt;

            if (info.getBpm().hasValue())
                bpm = *info.getBpm();

            auto timeSignature = info.getTimeSignature();
            double numerator = 4;
            if (timeSignature)
            {
                auto ts = *timeSignature;
                numerator = ts.numerator;
                timeSigNum = numerator;
            }
        }

        // Calculate delay time using the normalized value
        return BeatDivisionCalculator::calculateDelaySeconds (normalizedValue, bpm, timeSigNum);
    }
}

float HarmonicDelayProcessor::calculatePitchModifiedDelay (float baseTimeSeconds) const
{
    auto* pitchOffsetParam = apvts.getRawParameterValue (Params::pitchOffsetID);

    if (pitchOffsetParam == nullptr)
        return baseTimeSeconds;

    int pitchOffset = static_cast<int> (pitchOffsetParam->load());

    // Calculate pitch-modified delay time
    // Using the formula: newTime = baseTime * 2^(-pitchOffset/12)
    if (pitchOffset == 0)
        return baseTimeSeconds;

    float ratio = std::pow (2.0f, -pitchOffset / 12.0f);
    float modifiedTime = baseTimeSeconds * ratio;

    // Clamp the delay time to min/max values
    return juce::jlimit (Params::minDelaySeconds, Params::maxDelaySeconds, modifiedTime);
}

float HarmonicDelayProcessor::getSmoothedDelayTime() const
{
    return currentSmoothedDelayTime;
}

void HarmonicDelayProcessor::updateSmoothedValues (juce::AudioPlayHead* playHead)
{
    // Calculate the target delay time
    float baseTime = calculateDelayTimeSeconds (playHead);
    float targetDelayTime = calculatePitchModifiedDelay (baseTime);

    // Get the current ramp time from parameters
    auto* timeRampParam = apvts.getRawParameterValue (Params::timeRampID);
    float currentRampTime = timeRampParam != nullptr ? timeRampParam->load() : defaultTimeRamp;

    // Check if the ramp time has changed
    if (std::abs (currentRampTime - lastRampTime) > 0.001f)
    {
        double currentSampleRateValue = currentSampleRate.load();
        smoothedDelayTime.reset (currentSampleRateValue, currentRampTime);
        lastRampTime = currentRampTime;
        OSLog("Smoother reset with ramp time: " + std::to_string(currentRampTime));
    }

    // Update the smoothed value target - this will cause the value to ramp
    smoothedDelayTime.setTargetValue (targetDelayTime);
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
void HarmonicDelayProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    copyXmlToBinary (*xml, destData);
}

void HarmonicDelayProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xmlState (getXmlFromBinary (data, sizeInBytes));
    if (xmlState != nullptr)
        apvts.replaceState (juce::ValueTree::fromXml (*xmlState));
}

//==============================================================================
// This creates new instances of the plugin..
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new HarmonicDelayProcessor();
}

void HarmonicDelayProcessor::setStepValueFromUI(int index, float value)
{
    OSLog("Setting step value from UI: " + std::to_string(index) + " = " + std::to_string(value));
    if (index >= 0 && index < static_cast<int>(pendingSteps.size()))
    {
        pendingSteps[static_cast<size_t>(index)] = value;
        stepsNeedUpdate.store(true);
    }
}

void HarmonicDelayProcessor::updatePitchStepSequencer (juce::AudioPlayHead* jucePlayHead)
{
    // Check if steps need updating
    if (stepsNeedUpdate.exchange(false))
    {
        pitchStepSequencer_.setSteps(pendingSteps);
    }

    auto* stepsPerQuarterParam = apvts.getRawParameterValue (Params::stepDurationID);
    if (stepsPerQuarterParam != nullptr)
    {
        float stepsPerQuarter = stepsPerQuarterParam->load();
        pitchStepSequencer_.setStepsPerQuarter (stepsPerQuarter);
        
        // If playhead is null but transport is running, use internal clock
        if (jucePlayHead == nullptr && isInternalClockRunning_)
        {
            // If we were previously using host clock, reset internal clock
            if (!wasUsingInternalClock_)
            {
                pitchStepSequencer_.resetInternalClock();
                wasUsingInternalClock_ = true;
            }
        }
        else if (jucePlayHead != nullptr)
        {
            // We have a valid playhead, so we're not using internal clock
            wasUsingInternalClock_ = false;
        }
        
        // Process will use either host clock or internal clock based on jucePlayHead
        pitchStepSequencer_.process(apvts, jucePlayHead);
    }
}

void HarmonicDelayProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ignoreUnused (midiMessages);

    juce::ScopedNoDenormals noDenormals;
    auto totalNumInputChannels = getTotalNumInputChannels();
    auto totalNumOutputChannels = getTotalNumOutputChannels();

    // Clear any unused output channels
    for (auto i = totalNumInputChannels; i < totalNumOutputChannels; ++i)
        buffer.clear (i, 0, buffer.getNumSamples());

    // Get the delay buffer snapshot
    auto delayBufferReadPtr = delayBufferSource.get();
    if (!delayBufferReadPtr)
        return; // Early return if buffer not initialized

    auto jucePlayHead = getPlayHead();
    // Update smoothed values for this block
    updateSmoothedValues (jucePlayHead);
    updatePitchStepSequencer (jucePlayHead);

    // Get feedback parameter
    auto* feedbackParam = apvts.getRawParameterValue (Params::feedbackID);
    float feedback = feedbackParam != nullptr ? feedbackParam->load() : defaultFeedback;

    // Get wet/dry mix parameter
    auto* wetDryParam = apvts.getRawParameterValue (Params::wetDryMixID);
    float wetDry = wetDryParam != nullptr ? wetDryParam->load() : defaultWetDry;

    // Pre-calculate all smoothed values for this block
    auto numSamples = buffer.getNumSamples();

    jassert (smoothedValuesForBlock.size() >= numSamples);

    for (size_t i = 0; i < static_cast<size_t> (numSamples); ++i)
    {
        smoothedValuesForBlock[i] = smoothedDelayTime.getNextValue();
    }

    auto currentSampleRateValue = currentSampleRate.load();

    // Debug the parameters if needed
    if (buffer.getNumSamples() > 0)
    {
        // OSLog("Processing with delay=" + std::to_string(smoothedValuesForBlock[0]) + "s, "
        //       + "wet/dry=" + std::to_string(wetDry) + ", feedback=" + std::to_string(feedback));
    }

    // Simple, straightforward processing - DelayLine handles the pointers internally
    for (int channel = 0; channel < totalNumInputChannels; ++channel)
    {
        auto* channelData = buffer.getWritePointer (channel);

        for (size_t i = 0; i < static_cast<size_t> (numSamples); ++i)
        {
            // Get the current dry sample
            float drySample = channelData[i];

            // Calculate delay time in samples
            float delaySamples = smoothedValuesForBlock[i] * static_cast<float> (currentSampleRateValue);
            delaySamples = std::max (1.0f, delaySamples); // Ensure valid delay

            // Get the delayed sample
            float delayedSample = delayBufferReadPtr->popSample (channel, delaySamples);

            // Create new sample with feedback added
            float inputWithFeedback = drySample + (delayedSample * feedback);

            // Push the new sample to the delay line
            delayBufferReadPtr->pushSample (channel, inputWithFeedback);

            // Mix dry and wet signal for output
            channelData[i] = (drySample * (1.0f - wetDry)) + (delayedSample * wetDry);
        }
    }
    currentSmoothedDelayTime = smoothedValuesForBlock[static_cast<size_t> (numSamples - 1)];
}