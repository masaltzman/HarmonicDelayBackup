#include <juce_dsp/juce_dsp.h>
#include <juce_audio_processors/juce_audio_processors.h> // For SmoothedValue

class OversampledDelay
{
public:
    OversampledDelay() : oversampler(2, 1, juce::dsp::Oversampling<float>::FilterType::filterHalfBandFIREquiripple) // Example: 2x OS
    {} 

    void prepare(const juce::dsp::ProcessSpec& spec, float maxDelaySeconds)
    {
        hostSpec = spec;
        hostSampleRate = spec.sampleRate;
        DBG("hostSampleRate: " << hostSampleRate);
        DBG("OversampledDelay::prepare called. MaxBlockSize received: " + juce::String(spec.maximumBlockSize)); // Log input
        
        // Prepare Oversampler
        oversampler.reset();
        oversampler.initProcessing(spec.maximumBlockSize);
        DBG("OversampledDelay::prepare finished initProcessing.");

        oversamplingFactor = static_cast<int>(oversampler.getOversamplingFactor());
        oversampledRate = hostSampleRate * oversamplingFactor;
        DBG("oversampledRate: " << oversampledRate);

        // Prepare Delay Line for Oversampled Rate
        juce::dsp::ProcessSpec oversampledSpec = spec;
        oversampledSpec.sampleRate = oversampledRate;
        // Note: Max block size for delay line doesn't change, 
        // it processes data internally sample-by-sample from the oversampled block
        
        int maxOversampledDelaySamples = static_cast<int>(maxDelaySeconds * oversampledRate);
        // Add some safety margin maybe?
        maxOversampledDelaySamples = std::max(maxOversampledDelaySamples, 1); // Ensure at least 1 sample

        delayLine.reset();
        delayLine.prepare(oversampledSpec); 
        delayLine.setMaximumDelayInSamples(maxOversampledDelaySamples);
        currentMaxDelaySamples = maxOversampledDelaySamples;

        // Initialize delay line with zeros
        for (int ch = 0; ch < spec.numChannels; ++ch) {
            for (int i = 0; i < maxOversampledDelaySamples; ++i) {
                delayLine.pushSample(ch, 0.0f);
            }
        }

        // Prepare SmoothedValue (optional - could still be outside)
        // smoothedDelay.reset(oversampledRate, 0.1); // Example smoothing time
    }

    // Process method takes context and parameters
    void process(juce::dsp::ProcessContextReplacing<float>& context,
                 float targetDelaySeconds, // Target delay from host
                 const std::vector<float>& smoothedHostDelayValues, // Pre-smoothed values for the HOST block
                 float feedback,
                 float wetDry)
    {
        // --- Upsample ---
        auto oversampledBlock = oversampler.processSamplesUp(context.getInputBlock());
        auto numOversampledSamples = oversampledBlock.getNumSamples();
        int numChannels = oversampledBlock.getNumChannels();

        // --- Process at Oversampled Rate ---
        for (int channel = 0; channel < numChannels; ++channel)
        {
            auto* oversampledChannelData = oversampledBlock.getChannelPointer(channel);

            for (size_t i = 0; i < numOversampledSamples; ++i)
            {
                // Get dry sample
                float drySample = oversampledChannelData[i];

                // *** Calculate delay time for THIS oversampled sample ***
                // Option 1: Use pre-smoothed host values (simpler)
                size_t hostSampleIndex = i / static_cast<size_t>(oversamplingFactor);
                hostSampleIndex = std::min(hostSampleIndex, smoothedHostDelayValues.size() - 1); // Clamp index
                float currentSmoothedDelaySecs = smoothedHostDelayValues[hostSampleIndex];
                
                // Option 2: Interpolate between pre-smoothed host values (smoother)
                // float interpFactor = (float)(i % oversamplingFactor) / (float)oversamplingFactor;
                // size_t hostIdx1 = i / oversamplingFactor;
                // size_t hostIdx2 = std::min(hostIdx1 + 1, smoothedHostDelayValues.size() - 1);
                // float val1 = smoothedHostDelayValues[hostIdx1];
                // float val2 = smoothedHostDelayValues[hostIdx2];
                // float currentSmoothedDelaySecs = val1 + interpFactor * (val2 - val1);

                // Option 3: Use internal SmoothedValue (if targetDelaySeconds is constant for block)
                // smoothedDelay.setTargetValue(targetDelaySeconds); 
                // float currentSmoothedDelaySecs = smoothedDelay.getNextValue(); 
                // ^^ This needs careful thought - only call getNextValue() appropriate number of times

                // Calculate delay in SAMPLES using OVERSAMPLED rate
                float delaySamples = currentSmoothedDelaySecs * (float)oversampledRate;
                delaySamples = std::min(delaySamples, static_cast<float>(currentMaxDelaySamples - 1));
                delaySamples = std::max(1.0f, delaySamples);

                // Get delayed sample
                float delayedSample = delayLine.popSample(channel, delaySamples);

                // Feedback loop
                float inputWithFeedback = drySample + (delayedSample * feedback);
                delayLine.pushSample(channel, inputWithFeedback);

                // Apply Wet/Dry Mix
                oversampledChannelData[i] = (drySample * (1.0f - wetDry)) + (delayedSample * wetDry);
            }
        }

        // --- Downsample ---
        // oversampler.processSamplesDown(oversampledBlock); // Writes result back into context block
        oversampler.processSamplesDown(context.getOutputBlock());
    }

    void reset() {
        delayLine.reset();
        // Re-fill with zeros
        if (hostSpec.numChannels > 0 && currentMaxDelaySamples > 0) {
            for (int ch = 0; ch < hostSpec.numChannels; ++ch) {
                for (int i = 0; i < currentMaxDelaySamples; ++i) {
                    delayLine.pushSample(ch, 0.0f);
                }
            }
        }
        oversampler.reset();
    }


private:
    juce::dsp::Oversampling<float> oversampler;
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::Linear> delayLine;
    // juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothedDelay; // Optional internal smoothing

    juce::dsp::ProcessSpec hostSpec;
    double hostSampleRate = 44100.0;
    double oversampledRate = 44100.0;
    int oversamplingFactor = 1;
    int currentMaxDelaySamples = 0;
};