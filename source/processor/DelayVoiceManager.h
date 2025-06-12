#include "DelayVoice.h"

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>

#include <memory>
#include <vector>

constexpr float releaseThresh = 0.00001f;
// constexpr float releaseThresh = 0.1f;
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
            v->delay.setMix (0.5f);
            v->delay.setFeedback (.5f);
        }
        // currentLiveVoice = voices_[0].get();
        // currentLiveVoice->state = VoiceState::Live;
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
            if (v->state == VoiceState::Frozen || v->state == VoiceState::FrozenReleasing)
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
        else
        {
            DBG ("DelayVoiceManager::stealQuietestPlayingVoice: no quietest playing voice found");
            return nullptr;
        }
        DBG ("DelayVoiceManager::stealQuietestPlayingVoice: quietest " + std::to_string (quietest->id));
        return quietest;
    }

    void onDelayTimeChange (float newSec)
    {
        DelayVoice* v = findFirstState (VoiceState::Free);
        if (!v)
            v = stealQuietestPlayingVoice();
        jassert (v);

        // Apply fade-out to the end of the scratch buffer
        constexpr int fadeLength = 64; // samples
        int numSamples = v->scratch.getNumSamples();
        int numChannels = v->scratch.getNumChannels();
        if (numSamples > fadeLength) {
            for (int ch = 0; ch < numChannels; ++ch) {
                float* data = v->scratch.getWritePointer(ch);
                for (int i = 0; i < fadeLength; ++i) {
                    float gain = 1.0f - (float)i / (float)fadeLength;
                    data[numSamples - fadeLength + i] *= gain;
                }
            }
        }

        v->delay.setTargetDelay (newSec);
        v->state = VoiceState::Frozen;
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
            if (counter % 300 == 0)
                DBG ("DelayVoiceManager::processBlock: voice " + std::to_string (v->id) + " state " + v->getStateString());

            // Feed input or zeros depending on state
            if (v->state == VoiceState::Live || v->state == VoiceState::Free)
            {
                v->scratch.makeCopyOf(hostBlock, true);
                if (counter % 300 == 0)
                    DBG ("DelayVoiceManager::processBlock: voice " + std::to_string (v->id) + " RECORDING rms " + std::to_string (v->scratch.getRMSLevel (0, 0, hostBlock.getNumSamples())));
            }
            else // Frozen or FrozenReleasing
            {
                v->scratch.clear(); // feed zeros
            }

            v->delay.setMix(1.0f); // Ensure wet-only output
            v->delay.processBlock(v->scratch);
            v->delay.setFeedback(feedback);
            // Remove per-voice wet/dry mix setting

            float rms = 0.f;
            switch (v->state)
            {
                case VoiceState::Live:
                    mix.addFrom(0, 0, v->scratch, 0, 0, hostBlock.getNumSamples());
                    break;
                case VoiceState::Frozen:
                    rms = v->scratch.getRMSLevel(0, 0, hostBlock.getNumSamples());
                    if (rms < releaseThresh)
                    {
                        DBG ("DelayVoiceManager::processBlock: voice " + std::to_string (v->id) + " STARTING release, gain " + std::to_string (v->releaseGain) + " rms " + std::to_string (rms));
                        v->state = VoiceState::FrozenReleasing;
                    }
                    else
                    {
                        if (counter % 300 == 0)
                            DBG ("DelayVoiceManager::processBlock: voice " + std::to_string (v->id) + " state " + v->getStateString() + " rms " + std::to_string (rms) + " delay " + std::to_string (v->delay.measureDelay()));
                    }
                    mix.addFrom(0, 0, v->scratch, 0, 0, hostBlock.getNumSamples());
                    break;
                case VoiceState::FrozenReleasing:
                    v->releaseGain -= releaseStep;
                    if (counter % 300 == 0)
                        DBG ("DelayVoiceManager::processBlock: voice " + std::to_string (v->id) + " releasing, gain " + std::to_string (v->releaseGain));
                    // TODO: multi channel, this only works for mono
                    mix.addFromWithRamp(0, 0, v->scratch.getReadPointer(0), hostBlock.getNumSamples(), v->releaseGain + releaseStep, v->releaseGain);
                    if (v->releaseGain <= 0.f)
                    {
                        v->state = VoiceState::Free;
                        DBG ("DelayVoiceManager::processBlock: voice " + std::to_string (v->id) + " released");
                    }
                    break;
                case VoiceState::Free:
                default:
                    // Do not add to mix
                    break;
            }
        }
        // Apply wet/dry mix at the manager level
        // hostBlock contains dry signal; mix contains wet
        hostBlock.applyGain(1.0f - wetDry); // scale dry
        hostBlock.addFrom (0, 0, mix, 0, 0, hostBlock.getNumSamples(), wetDry); // add wet
    }

    void releaseResources()
    {
        voices_.clear();
    }

private:
    std::vector<std::unique_ptr<DelayVoice>> voices_;
    double sampleRateHz_ = 48000.f;
    // DelayVoice* currentLiveVoice = nullptr;
};
