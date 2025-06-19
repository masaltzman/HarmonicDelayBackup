#include "HarmonicDelayProcessor.h"
#include "../params/Params.h"
#include "../ui/HarmonicDelayEditor.h"
#include "../utils/BeatDivisionCalculator.h"
#include "../utils/OSLog.h"
#include "PitchStepSequencer.h"

#include <cmath>
#include <juce_core/juce_core.h>

// VERY IMPORTANT: some of the code for the JUCE AudioProcessor is in the HarmonicDelayProcessorParams.cpp file
// DO NOT DUPLICATE CODE THAT IS ALREADY IN HarmonicDelayProcessorParams.cpp

HarmonicDelayProcessor::HarmonicDelayProcessor()
    : AudioProcessor (BusesProperties()
              .withInput ("Input", juce::AudioChannelSet::stereo(), true)
              .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "Parameters", createParameterLayout()),
      pluginContext (apvts, [this]() { return pitchStepSequencer_.getCurrentStep(); }, [this]() { return pitchStepSequencer_.getSteps(); })
{
    // Initialize with nullptr buffer
    // delayUnitSource.set (nullptr);
    // bufferSource.set (nullptr);

    // Initialize step sequencer
    pendingSteps.fill (0.0f);
    pitchStepSequencer_.initializeSteps();
}

HarmonicDelayProcessor::~HarmonicDelayProcessor()
{
    // delayUnitSource.cleanse();
    // bufferSource.cleanse();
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

//==============================================================================
void HarmonicDelayProcessor::prepareToPlay (double sampleRate, int expectedSamplesPerBlock)
{
    currentSampleRate = sampleRate;

    // Create processing spec for delay line
    juce::dsp::ProcessSpec spec;
    spec.sampleRate = sampleRate;
    spec.maximumBlockSize = static_cast<unsigned int> (expectedSamplesPerBlock);
    spec.numChannels = 2; // Stereo for now

    // Create and prepare new delay buffer
    // auto newBuffer = std::make_unique<OversampledTapeDelay> (2, Params::maxDelaySeconds, 4);
    // newBuffer->prepare (spec);
    // newBuffer->setTargetDelay (calculateDelayTimeSeconds (getPlayHead()));

    // Update the source and clean old buffers
    // delayUnitSource.set (std::move (newBuffer));
    // delayUnitSource.cleanse();
    delayVoiceManager_.prepare (spec, 16, Params::maxDelaySeconds, 4, 0.0025, calculateDelayTimeSeconds (getPlayHead()));

    // set initial delay time
    // delayVoiceManager_.onDelayTimeChange (calculateDelayTimeSeconds (getPlayHead()), expectedSamplesPerBlock);
}

void HarmonicDelayProcessor::releaseResources()
{
    // Set buffer to nullptr and clean up
    // delayUnitSource.set (nullptr);
    // delayUnitSource.cleanse();
    delayVoiceManager_.releaseResources();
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

BpmAndTimeSig HarmonicDelayProcessor::getBpmAndTimeSigFromPlayHead (juce::AudioPlayHead* playHead) const
{ // Get tempo and time signature from host
    auto positionInfoOpt = BeatDivisionCalculator::getPositionInfo (playHead);
    BpmAndTimeSig result;
    if (positionInfoOpt.hasValue())
    {
        auto info = *positionInfoOpt;

        if (info.getBpm().hasValue())
            result.bpm = *info.getBpm();

        auto timeSignature = info.getTimeSignature();
        if (timeSignature)
        {
            auto ts = *timeSignature;
            result.timeSigNum = ts.numerator;
        }
        else
        {
            result.timeSigNum = 4;
        }
    }
    return result;
}

// Helper methods
float HarmonicDelayProcessor::calculateDelayTimeSeconds (std::optional<juce::AudioPlayHead*> jucePlayHead) const
{
    auto* baseTimeParam = pluginContext.getAPVTS().getRawParameterValue (Params::baseTimeID);
    auto* timeModeParam = pluginContext.getAPVTS().getRawParameterValue (Params::timeModeID);

    if (baseTimeParam == nullptr || timeModeParam == nullptr)
        return defaultBaseTime;

    float baseTime = baseTimeParam->load();
    bool isBeatMode = timeModeParam->load() > 0.5f;

    if (!isBeatMode)
    {
        // Direct time mode - use the parameter value (in seconds)
        return baseTime;
    }
    double bpm = 120.0;
    double timeSigNum = 4.0;

    if (jucePlayHead.has_value())
    {
        auto bpmAndTimeSig = getBpmAndTimeSigFromPlayHead (jucePlayHead.value());
        bpm = bpmAndTimeSig.bpm;
        timeSigNum = bpmAndTimeSig.timeSigNum;
    }
    // Beat division mode - map baseTime from [0.01, 8.0] to [0.0, 1.0] for the calculator
    // This allows the parameter to maintain its native range while properly mapping to beat divisions
    float normalizedValue = juce::jmap (baseTime, Params::minDelaySeconds, Params::maxDelaySeconds, 0.0f, 1.0f);
    normalizedValue = juce::jlimit (0.0f, 1.0f, normalizedValue);

    // Calculate delay time using the normalized value
    return BeatDivisionCalculator::calculateDelaySeconds (normalizedValue, bpm, timeSigNum);
}

float HarmonicDelayProcessor::calculatePitchModifiedDelay (float baseTimeSeconds) const
{
    // Get the pitch offset from the parameter
    auto* pitchOffsetParam = apvts.getRawParameterValue (Params::pitchOffsetID);
    float pitchOffsetValue = pitchOffsetParam != nullptr ? pitchOffsetParam->load() : 0.0f;

    // Check if sequencer is active
    bool sequencerActive = apvts.getParameter (Params::sequencerActiveID)->getValue() > 0.5f;

    // If sequencer is active, add the step value to the base pitch offset
    if (sequencerActive)
    {
        int currentStep = pitchStepSequencer_.getCurrentStep();
        if (currentStep >= 0 && currentStep < 16)
        {
            // Add the sequencer step value to the parameter value
            pitchOffsetValue += pitchStepSequencer_.getStepValue (currentStep);
        }
    }

    // Calculate pitch-shifted time based on semitone conversion formula
    // For each semitone up, the time is multiplied by 2^(-1/12)
    // For each semitone down, the time is multiplied by 2^(1/12)
    float ratio = std::pow (2.0f, -pitchOffsetValue / 12.0f);
    float modifiedTime = baseTimeSeconds * ratio;

    // Clamp to min/max range
    return juce::jlimit (Params::minDelaySeconds, Params::maxDelaySeconds, modifiedTime);
}

void HarmonicDelayProcessor::setStepValueFromUI (int index, float value)
{
    OSLog ("Setting step value from UI: " + std::to_string (index) + " = " + std::to_string (value));
    if (index >= 0 && index < static_cast<int> (pendingSteps.size()))
    {
        // Get the current steps from the sequencer before modifying
        pendingSteps = pitchStepSequencer_.getSteps();
        // Now update only the specific step
        pendingSteps[static_cast<size_t> (index)] = value;
        stepsNeedUpdate.store (true);
    }
}

void HarmonicDelayProcessor::updatePitchStepSequencer (juce::AudioPlayHead* jucePlayHead)
{
    // Check if steps need updating
    if (stepsNeedUpdate.exchange (false))
    {
        pitchStepSequencer_.setSteps (pendingSteps);
    }

    auto* stepsPerQuarterParam = apvts.getRawParameterValue (Params::stepDurationID);
    if (stepsPerQuarterParam != nullptr)
    {
        int stepsPerQuarterIndex = static_cast<int> (stepsPerQuarterParam->load()); // this is an enum for the step duration name (e.g. "Quarter Note"), it is not the number of steps per quarter
        float stepsPerQuarter = Params::divisionsPerQuarter[stepsPerQuarterIndex];
        pitchStepSequencer_.setStepsPerQuarter (stepsPerQuarter);

        // Ensure sample rate is up to date for PPQ calculations
        pitchStepSequencer_.setSampleRate (currentSampleRate.load());

        // Get position info from the playhead
        juce::Optional<juce::AudioPlayHead::PositionInfo> positionInfo;

        if (jucePlayHead != nullptr)
            positionInfo = jucePlayHead->getPosition();

        // Process with either host timing or calculated timing
        pitchStepSequencer_.process (positionInfo);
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
    // Snapshot::ReadPtr<OversampledTapeDelay> delayUnit = delayUnitSource.get();
    // if (!delayUnit)
    // {
    //     DBG ("processBlock: delayUnit is null!");
    //     return; // Early return if buffer not initialized
    // }

    auto jucePlayHead = getPlayHead();

    updatePitchStepSequencer (jucePlayHead);

    // Get feedback parameter
    auto* feedbackParam = apvts.getRawParameterValue (Params::feedbackID);
    float feedback = feedbackParam != nullptr ? feedbackParam->load() : defaultFeedback;

    // Get wet/dry mix parameter
    auto* wetDryParam = apvts.getRawParameterValue (Params::wetDryMixID);
    float wetDry = wetDryParam != nullptr ? wetDryParam->load() : defaultWetDry;

    auto* timeRampSecParam = apvts.getRawParameterValue (Params::timeRampID);
    double timeRampSec = timeRampSecParam != nullptr ? timeRampSecParam->load() : 0.0025;

    float baseDelayTime = calculateDelayTimeSeconds (jucePlayHead);
    float delayTime = calculatePitchModifiedDelay (baseDelayTime);
    constexpr float delayTimeEpsilon = 1e-5f;
    if (std::abs (delayTime - currentDelayTime_) > delayTimeEpsilon)
    {
        delayVoiceManager_.onDelayTimeChange (delayTime, currentDelayTime_);
        currentDelayTime_ = delayTime;
        DBG ("processBlock: new delay time " + std::to_string (delayTime) + " feedback " + std::to_string (feedback) + " wetDry " + std::to_string (wetDry));
    }

    // --- Pass processing to the dedicated unit ---
    // delayUnit->setFeedback (feedback);
    // delayUnit->setMix (wetDry);
    // delayUnit->processBlock (buffer);
    delayVoiceManager_.processBlock (buffer, baseDelayTime, feedback, wetDry, timeRampSec);
}

// Static method implementation for build date/time
juce::String HarmonicDelayProcessor::getBuildDateTimeString()
{
    return juce::String (__DATE__) + " " + juce::String (__TIME__);
}