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
          anchorPending_ (false)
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
        for (int ch = 0; ch < numChannels_; ++ch)
        {
            // linear-interpolate from buffer_ using readHead_
            float delayed = readInterpolatedSample (ch);

            // wet/dry mix
            float dry = inCh[ch][0];
            outCh[ch][0] = dry * (1.0f - mix_)
                           + delayed * (mix_);

            // write new sample + feedback
            buffer_->setSample (ch, writeHead_, dry + feedback_ * delayed);
        }

        // 2) advance heads exactly once
        if (++writeHead_ >= buffer_->getNumSamples())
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
            DBG ("anchoring: " << targetDelaySamples_);
            setDelayInSamples (targetDelaySamples_);
            rateSmoother_.setCurrentAndTargetValue (1.0f);
            anchorPending_ = false;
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
        DBG ("setTargetDelay: " << newDelaySamples << " bendRatio: " << bendRatio);
    }

    /** Force an exact delay gap (kills any drift). */
    void setDelayInSamples (float delaySamples)
    {
        jassert (buffer_);
        readHead_ = static_cast<float> (writeHead_) - delaySamples;
        if (readHead_ < 0.0f)
            readHead_ += static_cast<float> (buffer_->getNumSamples());
        targetDelaySamples_ = delaySamples;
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
};
