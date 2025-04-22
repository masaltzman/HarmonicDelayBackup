#pragma once

#include <cmath>
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>

/**
    A sample-rate–agnostic circular buffer that handles smooth delay-time glides
    once you supply it the true (oversampled) sample rate in prepare().
*/
class TapeDelayBuffer
{
public:
    /**
       @param numChannels       number of audio channels
       @param maxDelaySamples   maximum delay in samples (already multiplied by oversample factor)
       @param rampTimeSeconds   real-world seconds over which to glide playback rate
    */
    TapeDelayBuffer (int numChannels,
        float maxDelaySeconds,
        double rampTimeSeconds = 0.005)
        : buffer_ (nullptr),
          numChannels_ (numChannels),
          maxDelaySeconds_ (maxDelaySeconds),
          rampTimeSeconds_ (rampTimeSeconds),
          sampleRateHz_ (0.0),
          writeHead_ (0),
          readHead_ (0.0f),
          targetDelaySamples_ (static_cast<float> (0.0f)),
          rateSmoother_ (1.0f),
          anchorPending_ (false)
    {
        DBG ("TapeDelayBuffer constructor, maxDelaySeconds: " << maxDelaySeconds_ << " rampTimeSeconds: " << rampTimeSeconds_);
    }

    /**
       Call once you know the true sample rate (e.g. hostRate * oversampleFactor).
    */
    void prepare (double sampleRateHz)
    {
        jassert (sampleRateHz > 0.0);
        sampleRateHz_ = sampleRateHz;
        auto numSamples = std::max<size_t> (1, size_t (maxDelaySeconds_ * sampleRateHz_));
        buffer_ = std::make_unique<juce::AudioBuffer<float>> (numChannels_,
            static_cast<int> (numSamples));
        rateSmoother_.reset (sampleRateHz_, rampTimeSeconds_);
        DBG ("TapeDelayBuffer prepare, numSamples: " << numSamples << " buffer size: " << buffer_->getNumSamples());
    }

    /** Zero buffer, heads, and restart glide at unity speed. */
    void clear()
    {
        jassert (buffer_ != nullptr); // must call prepare() first
        buffer_->clear();
        writeHead_ = 0;
        readHead_ = 0.0f;
        targetDelaySamples_ = 0.0f;
        rateSmoother_.reset (sampleRateHz_, rampTimeSeconds_);
    }

    /** Push one sample, advance write head, read one sample, advance read head. */
    inline float processSample (int channel, float inSample)
    {
        jassert (buffer_ != nullptr); // must call prepare() first
        jassert (channel >= 0 && channel < buffer_->getNumChannels());
        // --- write ---
        buffer_->setSample (channel, writeHead_, inSample);
        const size_t bufferSize = buffer_->getNumSamples();
        if (++writeHead_ >= bufferSize)
            writeHead_ = 0;

        // --- linear interp read ---
        float readHeadFloor = std::floor (readHead_);
        int idx0 = static_cast<int> (readHeadFloor) % static_cast<int> (bufferSize);
        int idx1 = (idx0 + 1) % static_cast<int> (bufferSize);
        float frac = readHead_ - readHeadFloor;
        float s0 = buffer_->getSample (channel, idx0);
        float s1 = buffer_->getSample (channel, idx1);
        float out = s0 + frac * (s1 - s0);

        // --- advance read head with smoothing ---
        float rate = rateSmoother_.getNextValue();
        readHead_ += rate;
        if (readHead_ >= static_cast<float> (bufferSize))
            readHead_ -= static_cast<float> (bufferSize);
        else if (readHead_ < 0.0f)
            readHead_ += static_cast<float> (bufferSize);

        // --- re-anchor if within half a sample of target, meaning we're done ramping and can go back to unity ---
        if (anchorPending_
            && std::abs (measureDelay() - targetDelaySamples_) < 0.5f)
        {
            setDelayInSamples (targetDelaySamples_);
            rateSmoother_.setCurrentAndTargetValue (1.0f); // go back to unity
            anchorPending_ = false; // done anchoring
        }

        return out;
    }

    /** Glide smoothly to a new delay gap (in samples). */
    void setTargetDelay (float newDelaySamples)
    {
        jassert (buffer_ != nullptr); // must call prepare() first
        jassert (newDelaySamples >= 0.0f && newDelaySamples <= buffer_->getNumSamples());
        jassert (sampleRateHz_ > 0.0);
        float currentGap = measureDelay();
        anchorPending_ = true;
        targetDelaySamples_ = newDelaySamples;
        float bendRatio = (newDelaySamples > 0.0f)
                              ? (currentGap / newDelaySamples)
                              : 1.0f;
        rateSmoother_.setTargetValue (bendRatio);
        // once the smoother is done ramping, that doesn't mean that we have reached the target delay
        // the smoother is controller the rate, not the delay
    }

    /** Force an exact delay gap (kills any drift). */
    void setDelayInSamples (float delaySamples)
    {
        jassert (buffer_ != nullptr);
        readHead_ = static_cast<float> (writeHead_) - delaySamples;
        if (readHead_ < 0.0f)
            readHead_ += static_cast<float> (buffer_->getNumSamples());
        targetDelaySamples_ = delaySamples;
    }

    /** How many samples currently separate write head from read head. */
    float measureDelay() const
    {
        jassert (buffer_ != nullptr); // must call prepare() first
        float diff = static_cast<float> (writeHead_) - readHead_;
        if (diff < 0.0f)
            diff += static_cast<float> (buffer_->getNumSamples());
        return diff;
    }

private:
    std::unique_ptr<juce::AudioBuffer<float>> buffer_;
    int numChannels_;
    float maxDelaySeconds_;
    double rampTimeSeconds_;
    double sampleRateHz_;
    size_t writeHead_;
    float readHead_;
    float targetDelaySamples_;
    juce::SmoothedValue<float> rateSmoother_;
    bool anchorPending_ = false;
};
