#include "DelayVoice.h"

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>

#include <memory>
#include <vector>

constexpr float releaseThresh = 0.001f;
constexpr float releaseStep = 0.01f;

class DelayVoiceManager
{
public:
    void prepare (const juce::dsp::ProcessSpec& spec,
        int maxVoices,
        float maxDelaySec,
        size_t osFactor,
        double rampSec)
    {
        sampleRateHz_ = spec.sampleRate;
        voices_.resize (static_cast<size_t> (maxVoices));
        int i = 0;
        for (auto& v : voices_)
        {
            v = std::make_unique<DelayVoice> (spec.numChannels, maxDelaySec, osFactor, rampSec);
            v->prepare (spec);
            v->id = i++;
            v->delay.setMix (1.0f);
            v->delay.setFeedback (.5f);
        }
        currentLiveVoice = voices_[0].get();
        currentLiveVoice->state = VoiceState::Live;
    }

    DelayVoice* findFirstState (VoiceState state)
    {
        for (auto& v : voices_)
            if (v->state == state)
                return v.get();
        return nullptr;
    }

    DelayVoice* findQuietestPlayingVoice()
    {
        DelayVoice* quietest = nullptr;
        float quietestRMS = 1.0f;
        for (auto& v : voices_)
        {
            if (v->state == VoiceState::PlaybackOnly || v->state == VoiceState::Releasing)
            {
                float rms = v->delay.getRMS();
                if (rms < quietestRMS)
                {
                    quietestRMS = rms;
                    quietest = v.get();
                }
            }
        }
        return quietest;
    }

    DelayVoice* stealQuietestPlayingVoice()
    {
        auto* quietest = findQuietestPlayingVoice();
        if (quietest)
            quietest->state = VoiceState::Free;
        DBG ("stealQuietestPlayingVoice: quietest " + std::to_string (quietest->id));
        return quietest;
    }

    void onDelayTimeChange (float newSec)
    {
        DelayVoice* live = currentLiveVoice;
        live->recordEnabled = false; // freeze buffer
        live->delay.setTargetDelay (newSec); // pitch-shift
        live->state = VoiceState::PlaybackOnly;
        DBG ("onDelayTimeChange: live voice " + std::to_string (live->id) + " state " + live->getStateString() + " target delay " + std::to_string (newSec));

        DelayVoice* v = findFirstState (VoiceState::Free);
        if (!v)
            v = stealQuietestPlayingVoice();
        jassert (v);

        DBG ("onDelayTimeChange: using voice " + std::to_string (v->id));
        v->delay.resetToDelay (newSec); // no ramp, clear buf
        v->recordEnabled = true;
        v->state = VoiceState::Live;
        DBG ("onDelayTimeChange: using voice " + std::to_string (v->id) + " state " + v->getStateString() + " delay " + std::to_string (v->delay.measureDelay()));
        currentLiveVoice = v;
    }

    void processBlock (juce::AudioBuffer<float>& hostBlock, float feedback, float wetDry)
    {
        static long counter = 0;
        juce::AudioBuffer<float> mix;
        mix.setSize (hostBlock.getNumChannels(), hostBlock.getNumSamples(), false, false, false);
        mix.clear();
        counter++;
        for (auto& v : voices_)
        {
            if (counter % 600 == 0)
                DBG ("processBlock: voice " + std::to_string (v->id) + " state " + v->getStateString());
            if (v->state == VoiceState::Free)
                continue;

            // 1. build input buffer for this voice
            if (v->recordEnabled)
                v->scratch.makeCopyOf (hostBlock, true); // dry input
            else
                v->scratch.clear(); // feed zeros

            // 2. process delay
            v->delay.processBlock (v->scratch); // TODO: is this necessary for free voices?
            v->delay.setFeedback (feedback);
            // v->delay.setMix (wetDry);

            // 3. mix if audible
            float rms = 0.f;
            switch (v->state)
            {
                case VoiceState::Live:
                case VoiceState::PlaybackOnly:

                    mix.addFrom (0, 0, v->scratch, 0, 0, hostBlock.getNumSamples());
                    rms = v->scratch.getRMSLevel (0, 0, hostBlock.getNumSamples());
                    if (v->state == VoiceState::PlaybackOnly && rms < releaseThresh)
                    {
                        DBG ("processBlock: voice " + std::to_string (v->id) + " STARTING release, gain " + std::to_string (v->releaseGain) + " rms " + std::to_string (rms));
                        v->state = VoiceState::Releasing;
                    }
                    else
                    {
                        if (counter % 100 == 0)
                            DBG ("processBlock: voice " + std::to_string (v->id) + " state " + v->getStateString() + " rms " + std::to_string (rms) + " delay " + std::to_string (v->delay.measureDelay()));
                    }
                    break;

                case VoiceState::Releasing:
                    v->releaseGain -= releaseStep;
                    if (counter % 100 == 0)
                        DBG ("processBlock: voice " + std::to_string (v->id) + " releasing, gain " + std::to_string (v->releaseGain));
                    // TODO: multi channel, this only works for mono
                    mix.addFromWithRamp (0, 0, v->scratch.getReadPointer (0), hostBlock.getNumSamples(), v->releaseGain + releaseStep, v->releaseGain);
                    if (v->releaseGain <= 0.f)
                    {
                        v->state = VoiceState::Free;
                        DBG ("processBlock: voice " + std::to_string (v->id) + " released");
                    }
                    break;

                case VoiceState::Free:
                default:
                    break;
            }
        }
        hostBlock.addFrom (0, 0, mix, 0, 0, hostBlock.getNumSamples(), wetDry); // wet-only add; dry already in io
    }

    void releaseResources()
    {
        voices_.clear();
    }

private:
    std::vector<std::unique_ptr<DelayVoice>> voices_;
    double sampleRateHz_ = 48000.f;
    DelayVoice* currentLiveVoice = nullptr;
};
