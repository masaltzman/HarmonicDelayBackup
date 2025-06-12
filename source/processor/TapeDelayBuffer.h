#pragma once

#include <cmath>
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
          rampComplete_ (false)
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
        auto numSamples = std::max<size_t> (1, size_t (maxDelaySeconds_ * sampleRateHz_));
        buffer_ = std::make_unique<juce::AudioBuffer<float>> (numChannels_,
            static_cast<int> (numSamples));
        rateSmoother_.reset (sampleRateHz_, rampTimeSeconds_);
        DBG ("TapeDelayBuffer prepare: buffer size=" << buffer_->getNumSamples());
        runningPower_.assign (numChannels_, 0.0f);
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
    // for N channels, you could take float* const inCh[] and float* const outCh[]
    void processFrame (const float* const* inCh, float* const* outCh)
    {
        // 1) per-channel read/mix/write at current head-positions
        for (int ch = 0; ch < (int) numChannels_; ++ch)
        {
            // 0) value that's about to be overwritten
            float oldSample = buffer_->getSample (ch, (int) writeHead_);
            runningPower_[ch] -= oldSample * oldSample;

            // 1) delayed read …
            float delayed = readInterpolatedSample (ch);

            // 2) wet/dry mix
            float dry = inCh[ch][0];
            float wetSample = delayed * mix_;
            float out = dry * (1.0f - mix_) + wetSample;
            outCh[ch][0] = out;

            // 3) write with feedback
            float newSample = dry + feedback_ * delayed;
            buffer_->setSample (ch, (int) writeHead_, newSample);

            // 4) add new power contribution
            runningPower_[ch] += newSample * newSample;
        }

        // 2) advance heads exactly once
        if (++writeHead_ >= static_cast<size_t> (buffer_->getNumSamples()))
            writeHead_ = 0;

        float rate = rateSmoother_.getNextValue();
        readHead_ += rate;
        const float bufSize = (float) buffer_->getNumSamples();
        if (readHead_ >= bufSize)
            readHead_ -= bufSize;
        else if (readHead_ < 0.0f)
            readHead_ += bufSize;

        // 3) anchoring logic as before…
        if (anchorPending_ && std::abs (measureDelay() - targetDelaySamples_) < 0.5f)
        {
            DBG ("TapeDelayBuffer::processFrame: anchoring: " << targetDelaySamples_);
            setDelayInSamples (targetDelaySamples_);
            rateSmoother_.setCurrentAndTargetValue (1.0f);
            anchorPending_ = false;
            rampComplete_ = true;
        }
    }

    inline float readInterpolatedSample (int channel)
    {
        jassert (buffer_);
        jassert (channel >= 0 && channel < buffer_->getNumChannels());
        const size_t bufferSize = buffer_->getNumSamples();
         // --- read delayed sample ---
        float readFloor = std::floor (readHead_);
        int idx0 = static_cast<int> (readFloor) % static_cast<int> (bufferSize);
        int idx1 = (idx0 + 1) % static_cast<int> (bufferSize);
        float frac = readHead_ - readFloor;
        float s0 = buffer_->getSample (channel, idx0);
        float s1 = buffer_->getSample (channel, idx1);
        float delayed = s0 + frac * (s1 - s0);
        return delayed;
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
        float currentGap = measureDelay();
        anchorPending_ = true;
        targetDelaySamples_ = newDelaySamples;
        float bendRatio = (newDelaySamples > 0.0f)
                              ? (currentGap / newDelaySamples)
                              : 1.0f;
        rateSmoother_.setTargetValue (bendRatio);
        DBG ("TapeDelayBuffer::setTargetDelay: " << newDelaySamples << " bendRatio: " << bendRatio << " currentGap: " << currentGap
        );
    }

    /** Force an exact delay gap (kills any drift). */
    void setDelayInSamples (float delaySamples)
    {
        jassert (buffer_);
        readHead_ = static_cast<float> (writeHead_) - delaySamples;
        if (readHead_ < 0.0f)
            readHead_ += static_cast<float> (buffer_->getNumSamples());
        targetDelaySamples_ = delaySamples;
        DBG ("TapeDelayBuffer::setDelayInSamples: " << delaySamples << " currentGap: " << measureDelay() << " readHead: " << readHead_ << " writeHead: " << writeHead_);
    }

    void resetToDelay (float delaySeconds)
    {
        clear();
        float delaySamples = static_cast<float> (delaySeconds * sampleRateHz_);
        jassert (delaySamples >= 0.0f && delaySamples <= buffer_->getNumSamples());
        setDelayInSamples (delaySamples);
        DBG ("TapeDelayBuffer::resetToDelay: " << delaySamples << " currentGap: " << measureDelay() << " readHead: " << readHead_ << " writeHead: " << writeHead_);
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

    bool isRampComplete() const
    {
        return rampComplete_;
    }

    /** Return current RMS level (linear) for a channel, or the max of all channels. */
    float getRMS (int channel = -1) const
    {
        jassert (buffer_);
        const float denom = (float) buffer_->getNumSamples();
        if (channel >= 0)
            return std::sqrt (std::max (runningPower_[channel] / denom, rmsEpsilon_));

        // Combined – steal the loudest voice threshold style
        float peakPower = 0.0f;
        for (auto p : runningPower_)
            peakPower = std::max (peakPower, p);
        return std::sqrt (std::max (peakPower / denom, rmsEpsilon_));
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
    bool rampComplete_;
    // Add after rampComplete_ …
    std::vector<float> runningPower_; // one per channel
    float rmsEpsilon_ = 1.0e-12f; // avoid sqrt(0)
};
