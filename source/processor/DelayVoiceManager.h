#include "DelayVoice.h"

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>

#include <memory>
#include <vector>

constexpr float releaseThresh = 0.001f;
// constexpr float releaseThresh = 0.1f;
constexpr float releaseStep = 0.01f;

class DelayVoiceManager
{
public:
    void prepare (const juce::dsp::ProcessSpec& spec,
        int maxVoices,
        float maxDelaySec,
        size_t osFactor,
        double rampSec,
        double startingDelaySec)
    {
        sampleRateHz_ = spec.sampleRate;
        numChannels_ = spec.numChannels;
        voices_.resize (static_cast<size_t> (maxVoices));
        int i = 0;
        DBG ("DelayVoiceManager::prepare: startingDelaySec: " + std::to_string (startingDelaySec));
        for (auto& v : voices_)
        {
            v = std::make_unique<DelayVoice> (spec.numChannels, maxDelaySec, osFactor, rampSec);
            v->prepare (spec);
            v->id = i++;
            v->delay.setMix (1.0f); // mix is applied to the sum of all playingvoices at the manager level
            v->delay.setFeedback (.5f);
            v->delay.resetToDelay (static_cast<float> (startingDelaySec));
            v->delay.setFrozen (false);
            v->state = VoiceState::Available;
        }
        wetSum.setSize (spec.numChannels, spec.maximumBlockSize, false, false, false);
        DBG ("DelayVoiceManager::prepare: maxDelaySec: " + std::to_string (maxDelaySec) + " startingDelaySec: " + std::to_string (startingDelaySec));
    }

    // need more sophisticated logic here, e.g. if there are multiple voices with the same RMS, choose the one that has been playing the longest
    // also choose releasing voices over frozen voices
    DelayVoice* findQuietestPlayingVoice()
    {
        DelayVoice* quietest = nullptr;
        float quietestRMS = 1.0f;
        for (auto& v : voices_)
        {
            float rms = v->delay.getRMS();
            if (rms < quietestRMS)
            {
                quietestRMS = rms;
                quietest = v.get();
            }
        }
        return quietest;
    }

    // needs to fade out the voice before stealing it
    DelayVoice* stealQuietestPlayingVoice()
    {
        auto* quietest = findQuietestPlayingVoice();
        if (quietest)
        {
            return quietest;
        }

        DBG ("DelayVoiceManager::stealQuietestPlayingVoice: no quietest playing voice found");
        return nullptr;
    }

    void onDelayTimeChange (float newDelayTime, float baseDelayTime)
    {
        DelayVoice* v = findAvailableVoice();
        if (!v)
            v = stealQuietestPlayingVoice();
        jassert (v);
        v->delay.clear();
        v->scratch.clear();
        v->delay.resetToDelay (baseDelayTime);
        v->playbackDelayTime = newDelayTime;
        v->samplesRecorded = 0;
        v->state = VoiceState::Recording; // must wait for anchor before freezing
        DBG ("onDelayTimeChange: freezing voice: " + std::to_string (v->id) + " baseDelayTime: " + std::to_string (baseDelayTime) + " new delay time: " + std::to_string (newDelayTime) + " rms: " + std::to_string (v->delay.getRMS()));
    }

    int getAudibleVoiceCount()
    {
        int activeVoices = 0;
        for (auto& v : voices_)
            if (v->state != VoiceState::Available)
                activeVoices++;
        return activeVoices;
    }

    void processBlock (juce::AudioBuffer<float>& hostBlock, float baseDelayTime, float feedback, float wetDry, double rampSec)
    {
        jassert (wetSum.getNumSamples() <= hostBlock.getNumSamples());
        static long debugCounter = 0;
        debugCounter++;
        wetSum.clear();
        if (debugCounter % 300 == 0)
        {
            // DBG ("begin of processBlock: wetSum rms: " + std::to_string (wetSum.getRMSLevel (0, 0, wetSum.getNumSamples())));
            // DBG ("begin of processBlock: hostBlock rms: " + std::to_string (hostBlock.getRMSLevel (0, 0, hostBlock.getNumSamples())));
        }

        int audibleVoiceCount = getAudibleVoiceCount();

        float globalWetMix = wetDry; // e.g. 1.0 for fully wet
        float maxVoiceGain = 1.0f; // cap individual voices
        float perVoiceGain = globalWetMix * maxVoiceGain / std::sqrt (audibleVoiceCount);

        for (auto& v : voices_)
        {
            jassert (v->scratch.getNumSamples() <= hostBlock.getNumSamples());
            if (debugCounter % 300 == 0)
                DBG ("Voice " + std::to_string (v->id) + " state " + v->getStateString() + " rms: " + std::to_string (v->delay.getRMS()));

            if (v->state == VoiceState::Available)
            {
                continue;
            }

            // need to fade in the voice recording starts, and fade out the voice when recording stops
            if (v->state == VoiceState::Recording)
            {
                v->samplesRecorded += hostBlock.getNumSamples();
                if (v->samplesRecorded >= v->playbackDelayTime * sampleRateHz_)
                {
                    v->state = VoiceState::Freezing;
                    v->delay.setTargetDelay (v->playbackDelayTime);
                }
                else
                {
                    // feed input samples to the voice for recording
                    for (int ch = 0; ch < hostBlock.getNumChannels(); ch++)
                    {
                        v->scratch.copyFrom (ch, 0, hostBlock.getReadPointer (ch), hostBlock.getNumSamples());
                    }
                    v->delay.processBlock (v->scratch);
                    if (debugCounter % 300 == 0)
                        DBG ("!!!Voice Recording: " + std::to_string (v->id) + " scratch rms: " + std::to_string (v->scratch.getRMSLevel (0, 0, v->scratch.getNumSamples())));
                }
                continue; // don't process this voice further, wait until it is freezing
            }

            v->delay.setFeedback (feedback); // all voices have the same feedback, including recording voices
            v->delay.setRampTime (rampSec);
            if (v->state == VoiceState::Freezing)
            {
                // complete the freeze
                if (v->delay.isAnchored())
                {
                    v->state = VoiceState::Frozen;
                    // v->delay.setFrozen (true);
                    v->blocksSinceFrozen = 0;

                    // wait 25ms before checking for release, otherwise we might releae too early because the first few blocks might not be audible
                    v->requiredBlocksBeforeGate =
                        static_cast<int> (std::ceil (.25 * sampleRateHz_ / hostBlock.getNumSamples()));
                    DBG ("!!!Voice " + std::to_string (v->id) + " froze, requiredBlocksBeforeGate: " + std::to_string (v->requiredBlocksBeforeGate));
                }
            }

            // Fade-out logic & state transitions
            else if (v->state == VoiceState::Frozen)
            {
                ++v->blocksSinceFrozen;
                // if (v->blocksSinceFrozen > v->requiredBlocksBeforeGate && v->scratch.getRMSLevel (0, 0, hostBlock.getNumSamples()) < releaseThresh)
                if (v->blocksSinceFrozen > v->requiredBlocksBeforeGate && v->delay.getRMS() <= releaseThresh)
                {
                    DBG ("!!!Voice start releasing " + std::to_string (v->id));
                    v->state = VoiceState::FrozenReleasing;
                    v->releaseGain = 1.0f;
                }
            }
            else if (v->state == VoiceState::FrozenReleasing) // FrozenReleasing
            {
                v->releaseGain -= releaseStep;
                if (debugCounter % 300 == 0)
                    DBG ("!!!Voice releasing " + std::to_string (v->id) + " blocksSinceFrozen: " + std::to_string (v->blocksSinceFrozen) + " requiredBlocksBeforeGate: " + std::to_string (v->requiredBlocksBeforeGate) + " rms: " + std::to_string (v->delay.getRMS()) + " releaseThresh: " + std::to_string (releaseThresh));

                if (v->releaseGain <= 0.f)
                {
                    v->state = VoiceState::Available;
                    v->delay.resetToDelay (baseDelayTime);
                    v->delay.setFrozen (false);
                    v->delay.setFeedback (0.0f);
                    DBG ("!!!Voice released " + std::to_string (v->id));
                }
            }
            else
            {
                jassert (false);
            }
            v->scratch.clear();
            // get output from Frozen and FrozenReleasing, no input
            v->delay.processBlock (v->scratch);
            // Mix at unity, add scratch to wetSum
            for (int ch = 0; ch < wetSum.getNumChannels(); ++ch)
            {
                if (v->state == VoiceState::FrozenReleasing)
                    wetSum.addFromWithRamp (ch, 0, v->scratch.getReadPointer (ch), hostBlock.getNumSamples(), perVoiceGain * (v->releaseGain + releaseStep), perVoiceGain * v->releaseGain);
                else
                    wetSum.addFrom (ch, 0, v->scratch, ch, 0, hostBlock.getNumSamples(), perVoiceGain);
            }
            // if (debugCounter % 300 == 0)
            // {
            //     DBG ("Voice " + std::to_string (v->id) + " wetSum rms: " + std::to_string (wetSum.getRMSLevel (0, 0, wetSum.getNumSamples())));
            //     DBG ("Voice " + std::to_string (v->id) + " scratch rms: " + std::to_string (v->scratch.getRMSLevel (0, 0, v->scratch.getNumSamples())));
            // }
        }

        // Dry/wet blend
        hostBlock.applyGain (1.0f - wetDry);
        for (int ch = 0; ch < hostBlock.getNumChannels(); ++ch)
            hostBlock.addFrom (ch, 0, wetSum, ch, 0, hostBlock.getNumSamples(), wetDry);
        if (debugCounter % 300 == 0)
        {
            float hostBlockRMS = hostBlock.getRMSLevel (0, 0, hostBlock.getNumSamples());
            float wetSumRMS = wetSum.getRMSLevel (0, 0, wetSum.getNumSamples());
            // DBG ("End of processBlock: wetSum rms: " + std::to_string (wetSumRMS) + " hostBlock rms: " + std::to_string (hostBlockRMS) + " wetDry: " + std::to_string (wetDry));
            jassert (hostBlockRMS < 1.2f);
        }
    }

    void releaseResources()
    {
        voices_.clear();
    }

    DelayVoice* findAvailableVoice()
    {
        DelayVoice* available = nullptr;
        for (auto& v : voices_)
        {
            if (v->state == VoiceState::Available)
            {
                return v.get();
            }
        }
        DBG ("DelayVoiceManager::findAvailableVoice: no available voice found");
        return nullptr;
    }

private:
    std::vector<std::unique_ptr<DelayVoice>> voices_;
    double sampleRateHz_ = 48000.f;
    long voiceAllocationCounter_ = 0;
    juce::AudioBuffer<float> wetSum;
    int numChannels_ = 0;
};
