#include "HarmonicDelayProcessor.h"
#include "../params/Params.h"
#include "../utils/BeatDivisionCalculator.h"
#include "DelayBuffer.h"
#include "PitchStepSequencer.h"
#include "../utils/OSLog.h"

HarmonicDelayProcessor::HarmonicDelayProcessor()
    : AudioProcessor (BusesProperties()
              .withInput ("Input", juce::AudioChannelSet::stereo(), true)
              .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "Parameters", createParameterLayout()),
      pluginContext (apvts, [this]() { return pitchStepSequencer_.getCurrentStep(); })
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

    smoothedValuesForBlock.resize (static_cast<size_t> (expectedSamplesPerBlock * 8));

    juce::dsp::IIR::Coefficients<float>::Ptr coefficients = juce::dsp::IIR::Coefficients<float>::makeLowPass(sampleRate, static_cast<float>(sampleRate / 4.0), 1.0f); //Example cutoff freq 10kHz, Q=1
    filterSource_.set (std::make_unique<juce::dsp::IIR::Filter<float>>(coefficients));
    filterSource_.cleanse();

    auto oversampling = std::make_unique<juce::dsp::Oversampling<float>>(2, 2, juce::dsp::Oversampling<float>::FilterType::filterHalfBandFIREquiripple);
    oversampling->initProcessing (static_cast<size_t>(expectedSamplesPerBlock));
    oversampler_.set (std::move(oversampling));
    oversampler_.cleanse();

}

void HarmonicDelayProcessor::releaseResources()
{
    // Set buffer to nullptr and clean up
    delayBufferSource.set (nullptr);
    delayBufferSource.cleanse();
    filterSource_.set (nullptr);
    filterSource_.cleanse();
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

float HarmonicDelayProcessor::calculatePitchModifiedDelay(float baseTimeSeconds) const
{
    // Get the pitch offset from the parameter
    auto* pitchOffsetParam = apvts.getRawParameterValue(Params::pitchOffsetID);
    float pitchOffsetValue = pitchOffsetParam != nullptr ? pitchOffsetParam->load() : 0.0f;
    
    // Check if sequencer is active
    bool sequencerActive = apvts.getParameter(Params::sequencerActiveID)->getValue() > 0.5f;
    
    // If sequencer is active, add the step value to the base pitch offset
    if (sequencerActive)
    {
        int currentStep = pitchStepSequencer_.getCurrentStep();
        if (currentStep >= 0 && currentStep < 16)
        {
            // Add the sequencer step value to the parameter value
            pitchOffsetValue += pitchStepSequencer_.getStepValue(currentStep);
        }
    }
    
    // Calculate pitch-shifted time based on semitone conversion formula
    // For each semitone up, the time is multiplied by 2^(-1/12)
    // For each semitone down, the time is multiplied by 2^(1/12)
    float ratio = std::pow(2.0f, -pitchOffsetValue / 12.0f);
    float modifiedTime = baseTimeSeconds * ratio;
    
    // Clamp to min/max range
    return juce::jlimit(Params::minDelaySeconds, Params::maxDelaySeconds, modifiedTime);
}

float HarmonicDelayProcessor::getSmoothedDelayTime() const
{
    return currentSmoothedDelayTime;
}

void HarmonicDelayProcessor::updateSmoothedValues (juce::AudioPlayHead* jucePlayHead)
{
    // Calculate the target delay time
    float baseTime = calculateDelayTimeSeconds (jucePlayHead);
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
        int stepsPerQuarterIndex = static_cast<int>(stepsPerQuarterParam->load()); // this is an enum for the step duration name (e.g. "Quarter Note"), it is not the number of steps per quarter
        float stepsPerQuarter = Params::divisionsPerQuarter[stepsPerQuarterIndex];
        pitchStepSequencer_.setStepsPerQuarter (stepsPerQuarter);
        
        // Ensure sample rate is up to date for PPQ calculations
        pitchStepSequencer_.setSampleRate(currentSampleRate.load());
        
        // Get position info from the playhead
        juce::Optional<juce::AudioPlayHead::PositionInfo> positionInfo;
        
        if (jucePlayHead != nullptr)
            positionInfo = jucePlayHead->getPosition();
        
        // Process with either host timing or calculated timing
        pitchStepSequencer_.process(positionInfo);
    }
}

juce::dsp::AudioBlock<float> HarmonicDelayProcessor::getOversampledBlock (juce::dsp::ProcessContextReplacing<float>& context)
{
    auto oversampler = oversampler_.get();
    if (!oversampler)
        return {};
    return oversampler->processSamplesUp (context.getOutputBlock());
}

void HarmonicDelayProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ignoreUnused (midiMessages);

    juce::ScopedNoDenormals noDenormals;
    auto totalNumInputChannels = getTotalNumInputChannels();
    auto totalNumOutputChannels = getTotalNumOutputChannels();
    juce::dsp::AudioBlock<float> inputBlock = juce::dsp::AudioBlock<float> (buffer);

    juce::dsp::ProcessContextReplacing<float> context (inputBlock);
    auto oversampledBlock = getOversampledBlock (context);

    // Clear any unused output channels
    for (auto i = totalNumInputChannels; i < totalNumOutputChannels; ++i)
        buffer.clear (i, 0, buffer.getNumSamples());

    auto filter = filterSource_.get();

    // Get the delay buffer snapshot
    auto delayBufferReadPtr = delayBufferSource.get();
    if (!delayBufferReadPtr)
        return; // Early return if buffer not initialized

    auto jucePlayHead = getPlayHead();

    updatePitchStepSequencer (jucePlayHead);
    // Update smoothed values for this block
    updateSmoothedValues (jucePlayHead);

    // Get feedback parameter
    auto* feedbackParam = apvts.getRawParameterValue (Params::feedbackID);
    float feedback = feedbackParam != nullptr ? feedbackParam->load() : defaultFeedback;

    // Get wet/dry mix parameter
    auto* wetDryParam = apvts.getRawParameterValue (Params::wetDryMixID);
    float wetDry = wetDryParam != nullptr ? wetDryParam->load() : defaultWetDry;

    // Pre-calculate all smoothed values for this block
    auto numSamples = buffer.getNumSamples();

    jassert (smoothedValuesForBlock.size() >= static_cast<size_t>(numSamples));

    for (size_t i = 0; i < static_cast<size_t> (numSamples); ++i)
    {
        smoothedValuesForBlock[i] = smoothedDelayTime.getNextValue();
    }
    DBG("smoothedValuesForBlock: " + juce::String(smoothedValuesForBlock[0]));

    auto currentSampleRateValue = currentSampleRate.load();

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