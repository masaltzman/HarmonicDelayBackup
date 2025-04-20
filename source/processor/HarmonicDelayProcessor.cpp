#include "HarmonicDelayProcessor.h"
#include "../params/Params.h"
#include "../utils/BeatDivisionCalculator.h"
#include "../utils/OSLog.h"
#include "OversampledDelay.h"
#include "PitchStepSequencer.h"

HarmonicDelayProcessor::HarmonicDelayProcessor()
    : AudioProcessor (BusesProperties()
              .withInput ("Input", juce::AudioChannelSet::stereo(), true)
              .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "Parameters", createParameterLayout()),
      pluginContext (apvts, [this]() { return pitchStepSequencer_.getCurrentStep(); })
{
    // Initialize with nullptr buffer
    delayUnitSource.set (nullptr);

    // Initialize step sequencer
    pendingSteps.fill (0.0f);
    pitchStepSequencer_.initializeSteps();
}

HarmonicDelayProcessor::~HarmonicDelayProcessor()
{
    delayUnitSource.cleanse();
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
    auto newBuffer = std::make_unique<OversampledDelay>();
    newBuffer->prepare (spec, Params::maxDelaySeconds);

    // Update the source and clean old buffers
    delayUnitSource.set (std::move (newBuffer));
    delayUnitSource.cleanse();

    // Initialize smoothed value with the correct ramp time from parameters
    auto* timeRampParam = apvts.getRawParameterValue (Params::timeRampID);
    float initialRampTime = timeRampParam != nullptr ? timeRampParam->load() : defaultTimeRamp;
    smoothedDelayTime.reset (sampleRate, initialRampTime);

    // Initialize with the current delay time to avoid initial ramp
    float initialDelayTime = calculateDelayTimeSeconds (getPlayHead());
    initialDelayTime = calculatePitchModifiedDelay (initialDelayTime);
    smoothedDelayTime.setCurrentAndTargetValue (initialDelayTime);

    smoothedValuesForBlock.resize (static_cast<size_t> (expectedSamplesPerBlock * 8));

    auto oversampling = std::make_unique<juce::dsp::Oversampling<float>> (2, 2, juce::dsp::Oversampling<float>::FilterType::filterHalfBandFIREquiripple);
    oversampling->initProcessing (static_cast<size_t> (expectedSamplesPerBlock));
}

void HarmonicDelayProcessor::releaseResources()
{
    // Set buffer to nullptr and clean up
    delayUnitSource.set (nullptr);
    delayUnitSource.cleanse();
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
    // currentRampTime = calculateMinRampTime ();

    // Check if the ramp time has changed
    if (std::abs (currentRampTime - lastRampTime) > 0.001f)
    {
        double currentSampleRateValue = currentSampleRate.load();
        smoothedDelayTime.reset (currentSampleRateValue, currentRampTime);
        lastRampTime = currentRampTime;
        OSLog ("Smoother reset with ramp time: " + std::to_string (currentRampTime));
    }

    // Update the smoothed value target - this will cause the value to ramp
    smoothedDelayTime.setTargetValue (targetDelayTime);
}

void HarmonicDelayProcessor::setStepValueFromUI (int index, float value)
{
    OSLog ("Setting step value from UI: " + std::to_string (index) + " = " + std::to_string (value));
    if (index >= 0 && index < static_cast<int> (pendingSteps.size()))
    {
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

#include <cmath>
#include <algorithm>

/**
 * Computes the minimum ramp time (seconds) needed to move
 * from currentDelayTime to targetDelayTime without exceeding
 * a safe per‑sample pitch slew, scaled by oversamplingFactor.
 *
 * @param currentDelayTime    Current delay in seconds.
 * @param targetDelayTime     Desired delay in seconds.
 * @param oversamplingFactor  Oversampling factor (e.g. 1, 2, 4).
 * @return                    Minimum ramp time in seconds.
 */
double HarmonicDelayProcessor::calculateMinRampTime(double currentDelayTime,
                            double targetDelayTime,
                            double oversamplingFactor)
{
    // Base max pitch deviation per sample at 1× OS (≈±3 semitones/sample)
    constexpr double baseMaxDev = 0.25;

    // Scale it by oversampling (higher OS → more tolerance)
    double maxDev = baseMaxDev * std::max(1.0, oversamplingFactor);

    // Total time change needed
    double deltaT = std::abs(targetDelayTime - currentDelayTime);

    // Safe slew rate (seconds of delay change per second) per sample
    // = maxDev × delay length
    double safeDtDt = maxDev * currentDelayTime;

    // If safe slew is zero (e.g. currentDelayTime==0), no ramp needed
    if (safeDtDt <= 0.0)
        return 0.0;

    // Minimum seconds to accomplish deltaT at that slew
    return deltaT / safeDtDt;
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
    auto delayUnit = delayUnitSource.get();
    if (!delayUnit)
    {
        DBG ("processBlock: delayUnit is null!");
        return; // Early return if buffer not initialized
    }

    // Prepare context
    juce::dsp::AudioBlock<float> block (buffer);
    // IMPORTANT: Use ProcessContextReplacing if OversampledDelay::process expects it
    juce::dsp::ProcessContextReplacing<float> context (block);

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

    // Calculate smoothed values for this block at HOST rate
    auto numHostSamples = buffer.getNumSamples();
    jassert (smoothedValuesForBlock.size() >= static_cast<size_t> (numHostSamples));
    for (size_t i = 0; i < static_cast<size_t> (numHostSamples); ++i)
    {
        smoothedValuesForBlock[i] = smoothedDelayTime.getNextValue();
    }
    float targetDelayForBlock = smoothedValuesForBlock[static_cast<size_t> (numHostSamples) - 1]; // Or maybe the first value? Or average? Depends on needs.

    // --- Pass processing to the dedicated unit ---
    delayUnit->process (context,
        targetDelayForBlock, // Pass a single target or...
        smoothedValuesForBlock, // Pass the whole vector
        feedback,
        wetDry);

    // --- Update any remaining state ---
    currentSmoothedDelayTime = smoothedValuesForBlock[numHostSamples - 1];
}