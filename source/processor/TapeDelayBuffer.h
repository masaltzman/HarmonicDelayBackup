#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>

/**
    A sample-rate–agnostic circular buffer that handles smooth delay-time glides
    with wet/dry mix and feedback.
*/
class TapeDelayBuffer
{
public:
    /**
       @param numChannels       number of audio channels
       @param maxDelaySeconds   maximum delay in seconds (already multiplied by oversample factor)
       @param rampTimeSeconds   real-world seconds over which to glide playback rate
    */
    TapeDelayBuffer (size_t numChannels,
        float maxDelaySeconds,
        double rampTimeSeconds = 0.0025)
        : buffer_ (nullptr),
          numChannels_ (numChannels),
          maxDelaySeconds_ (maxDelaySeconds),
          rampTimeSeconds_ (rampTimeSeconds),
          sampleRateHz_ (0.0),
          writeHead_ (0),
          readHead_ (0.0f),
          targetDelaySamples_ (0.0f),
          rateSmoother_ (1.0f),
          mix_ (0.5f), // default 50/50 wet/dry mix
          feedback_ (0.0f), // default no feedback
          anchorPending_ (false),
          frozen_ (false)
    {
        DBG ("TapeDelayBuffer constructor: maxDelaySeconds=" << maxDelaySeconds_
                                                             << " rampTimeSeconds=" << rampTimeSeconds_);
    }

    size_t getNumChannels() const { return numChannels_; }

    /**
       Call once you know the true sample rate (e.g. hostRate * oversampleFactor).
    */
    void prepare (double sampleRateHz)
    {
        jassert (sampleRateHz > 0.0);
        sampleRateHz_ = sampleRateHz;
        auto numSamples = std::max<size_t> (1, size_t (maxDelaySeconds_ * 2 * sampleRateHz_)); // * 2 to account for pitch shift down 1 octave
        buffer_ = std::make_unique<juce::AudioBuffer<float>> (numChannels_,
            static_cast<int> (numSamples));
        rateSmoother_.reset (sampleRateHz_, rampTimeSeconds_);
        runningPower_.assign (numChannels_, 0.0f);
        DBG ("TapeDelayBuffer prepare: buffer size=" << buffer_->getNumSamples());
    }

    /** Zero buffer, heads, and restart glide at unity speed. */
    void clear()
    {
        jassert (buffer_ != nullptr);
        buffer_->clear();
        writeHead_ = 0;
        readHead_ = 0.0f;
        targetDelaySamples_ = 0.0f;
        rateSmoother_.reset (sampleRateHz_, rampTimeSeconds_);
    }

    void setFrozen (bool shouldFreeze)
    {
        rateSmoother_.setCurrentAndTargetValue (1.0f); // restart from unity

        frozen_ = shouldFreeze;

        if (frozen_)
        {
            // guarantee the read/write gap never drifts
            targetDelaySamples_ = measureDelay();
        }
    }

    // for N channels, you could take float* const inCh[] and float* const outCh[]
    void processFrame (const float* const* inCh, float* const* outCh)
    {
        // 1) per-channel read/mix/write at current head-positions
        for (int ch = 0; ch < numChannels_; ++ch)
        {
            // linear-interpolate from buffer_ using readHead_
            float delayed = readInterpolatedSample (ch);

            // output wet/dry mix
            // float dry = inCh[ch][0];
            float dry = frozen_ ? 0.0f : inCh[ch][0]; // mute input when frozen
            outCh[ch][0] = dry * (1.0f - mix_)
                           + delayed * (mix_);

            // --- write back ---
            // float fb = frozen_ ? 1.0f : feedback_; // recycle 100 % when frozen (100% feedback)
            float fb = feedback_; // allow frozen buffer to decay using feedback normally
            float newSample = dry + fb * delayed;
            buffer_->setSample (ch, (int) writeHead_, newSample);

            float p = 0.0f;
            if (frozen_)
                p = outCh[ch][0] * outCh[ch][0];
            else
                p = dry * dry;
            runningPower_[ch] = meterAlpha_ * runningPower_[ch] + (1.0f - meterAlpha_) * p;
        }

        // 2) advance heads exactly once
        if (++writeHead_ >= buffer_->getNumSamples())
            writeHead_ = 0;

        // 1. Fetch rate first (this advances the smoother)
        float rate = frozen_ ? 1.0f : rateSmoother_.getNextValue(); // rate is 1.0f when frozen
        static long debugCounter = 0;
        debugCounter++;
        // if (debugCounter % 300 == 0)
        //     DBG ("rate: " + std::to_string (rate) + " frozen: " + std::to_string (frozen_));

        // 2. Only anchor after BOTH conditions are true:
        // bool gapIsCorrect = std::abs (measureDelay() - targetDelaySamples_) < 0.5f;
        // bool glideFinished = !rateSmoother_.isSmoothing();

        readHead_ += rate;
        const float bufSize = (float) buffer_->getNumSamples();
        if (readHead_ >= bufSize)
            readHead_ -= bufSize;
        else if (readHead_ < 0.0f)
            readHead_ += bufSize;

        // if (anchorPending_ && gapIsCorrect && glideFinished)
        // {
        //     setDelayInSamples (targetDelaySamples_);
        //     anchorPending_ = false;
        //     DBG ("anchoring: " << targetDelaySamples_ << " wallClockTime: " << (juce::Time::getHighResolutionTicks() / 1000.0) << "ms");
        //     // rateSmoother_.setCurrentAndTargetValue (1.0f); // lock heads together
        // }

        // 3) anchor heads together
        auto rawErr = std::abs (measureDelay() - targetDelaySamples_);
        float err = std::min (rawErr, bufSize - rawErr); // shortest path around the ring
        if (anchorPending_ && err < 0.5f)
        {
            DBG ("anchored: " << targetDelaySamples_);
            setDelayInSamples (targetDelaySamples_);

            // Begin the second glide: current value stays as-is,
            // but the smoother now heads back toward 1.0.
            rateSmoother_.setTargetValue (1.0f);

            // (Optionally re-arm the reset time to guarantee identical ramp speed.)
            // rateSmoother_.reset (sampleRateHz_, rampTimeSeconds_);

            anchorPending_ = false;
        }
    }

    inline float
        readInterpolatedSample (int channel)
    {
        jassert (buffer_);
        jassert (channel >= 0 && channel < buffer_->getNumChannels());
        const size_t bufferSize = buffer_->getNumSamples();
        // --- read delayed sample ---
        float readFloor = std::floor (readHead_);
        float frac = readHead_ - readFloor;

        // Optimization: Check if frac is effectively zero
        // A small epsilon is used for robust floating-point comparison.
        // Adjust epsilon as needed; for frac derived from floor, 0.0f comparison might be okay
        // if readHead_ is guaranteed to be perfectly integer by setDelayInSamples.
        // However, a small epsilon is generally safer.
        const float epsilon = 1e-6f; // Or even smaller, e.g., std::numeric_limits<float>::epsilon()
        if (std::abs (frac) < epsilon)
        {
            // No interpolation needed, readHead_ is at an integer position
            int idx0 = static_cast<int> (readHead_); // Can use readHead_ directly if it's confirmed integer
            if (idx0 < 0)
                idx0 += bufferSize; // Ensure positive if readHead_ could have been negative before floor
            idx0 %= static_cast<int> (bufferSize);
            return buffer_->getSample (channel, idx0);
        }
        else
        {
            // Proceed with linear interpolation
            int idx0 = static_cast<int> (readFloor);
            // Ensure idx0 is positive before modulo, if readFloor could be negative.
            // Or ensure readHead_ is always kept positive by adding bufferSize before any modulo.
            // Assuming readHead_ is always kept in [0, bufferSize) by the main loop:
            // idx0 %= static_cast<int>(bufferSize); // Not strictly needed if readHead_ is always wrapped to [0, bufSize)

            // Simpler/safer way to handle negative readHead_ if it can occur *before* floor:
            // float positiveReadHead = readHead_;
            // while (positiveReadHead < 0.0f) positiveReadHead += bufferSize;
            // readFloor = std::floor(positiveReadHead);
            // frac = positiveReadHead - readFloor;
            // int idx0 = static_cast<int>(readFloor) % static_cast<int>(bufferSize);
            // This is already handled by your main loop's readHead_ wrapping, so current idx0 calc is likely fine.

            int idx1 = (idx0 + 1) % static_cast<int> (bufferSize);
            float s0 = buffer_->getSample (channel, idx0);
            float s1 = buffer_->getSample (channel, idx1);
            return s0 + frac * (s1 - s0);
        }
    }

    /** Set fraction [0..1] of wet/dry mix. */
    void setMix (float mix)
    {
        mix_ = juce::jlimit (0.0f, 1.0f, mix);
    }

    /** Set feedback amount (typically < 1.0 to avoid runaway). */
    void setFeedback (float fb)
    {
        feedback_ = juce::jlimit (-1.0f, 1.0f, fb);
    }

    /** Glide smoothly to a new delay gap (in samples). */
    void setTargetDelay (float newDelaySamples)
    {
        jassert (buffer_);
        jassert (newDelaySamples >= 0.0f && newDelaySamples <= buffer_->getNumSamples());
        jassert (!frozen_);
        frozen_ = false;
        float currentGap = measureDelay();
        anchorPending_ = true;
        targetDelaySamples_ = newDelaySamples;
        float bendRatio = (newDelaySamples > 0.0f)
                              ? (currentGap / newDelaySamples)
                              : 1.0f;
        DBG ("setTargetDelay: " << newDelaySamples << " bendRatio: " << bendRatio << " currentGap: " << currentGap << " rampTimeSeconds_: " << rampTimeSeconds_ << " wallClockTime: " << (juce::Time::getHighResolutionTicks() / 1000.0) << "ms");
        rateSmoother_.setTargetValue (bendRatio);
        updateMeterTimeConstant();
        // DBG ("setTargetDelay: " << newDelaySamples << " bendRatio: " << bendRatio << " currentGap: " << currentGap << " rampTimeSeconds_: " << rampTimeSeconds_ << " wallClockTime: " << (juce::Time::getHighResolutionTicks() / 1000.0) << "ms");
    }

    void updateMeterTimeConstant()
    {
        double tau = juce::jlimit (0.05, 3.0, targetDelaySamples_ / sampleRateHz_); // min 50 ms, max 3 s
        float alpha = std::exp (-1.0 / (sampleRateHz_ * tau));
        meterAlpha_ = alpha;
    }

    /** Force an exact delay gap (kills any drift). */
    void setDelayInSamples (float delaySamples)
    {
        jassert (buffer_);
        readHead_ = static_cast<float> (writeHead_) - delaySamples;
        if (readHead_ < 0.0f)
            readHead_ += static_cast<float> (buffer_->getNumSamples());
        targetDelaySamples_ = delaySamples;
        DBG ("setDelayInSamples: " << delaySamples << " readHead: " << readHead_ << " writeHead: " << writeHead_);
    }

    void resetToDelay (float delaySeconds)
    {
        clear();
        float delaySamples = static_cast<float> (delaySeconds * sampleRateHz_);
        jassert (delaySamples >= 0.0f && delaySamples <= buffer_->getNumSamples());
        setDelayInSamples (delaySamples);
        // DBG ("TapeDelayBuffer::resetToDelay: " << delaySamples << " currentGap: " << measureDelay() << " readHead: " << readHead_ << " writeHead: " << writeHead_);
    }

    /** How many samples currently separate write head from read head. */
    float measureDelay() const
    {
        jassert (buffer_);
        float diff = static_cast<float> (writeHead_) - readHead_;
        if (diff < 0.0f)
            diff += static_cast<float> (buffer_->getNumSamples());
        return diff;
    }

    void setRampTime (double rampTimeSeconds)
    {
        if (juce::approximatelyEqual (rampTimeSeconds_, rampTimeSeconds))
            return;
        rampTimeSeconds_ = rampTimeSeconds;
        rateSmoother_.reset (sampleRateHz_, rampTimeSeconds_);
        DBG ("TapeDelayBuffer::setRampTime: " << rampTimeSeconds_);
    }

    /** Return current RMS level (linear) for a channel, or the max of all channels. */
    float getRMS (int channel = -1) const
    {
        jassert (!runningPower_.empty());

        if (channel >= 0)
            return std::sqrt (std::max (runningPower_[channel], rmsEpsilon_));

        float peakPower = 0.0f;
        for (auto p : runningPower_)
            peakPower = std::max (peakPower, p);

        return std::sqrt (std::max (peakPower, rmsEpsilon_));
    }

    bool isAnchored() const
    {
        return !anchorPending_;
    }

private:
    std::unique_ptr<juce::AudioBuffer<float>> buffer_;
    size_t numChannels_;
    float maxDelaySeconds_;
    double rampTimeSeconds_;
    double sampleRateHz_;
    size_t writeHead_;
    float readHead_;
    float targetDelaySamples_;
    juce::SmoothedValue<float> rateSmoother_;
    float mix_;
    float feedback_;
    bool anchorPending_;
    bool frozen_ = false; // new member
    std::vector<float> runningPower_;
    const float rmsEpsilon_ = 1e-6f;
    float meterAlpha_ = 0.0f;
};
