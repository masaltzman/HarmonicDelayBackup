#include "DelayVoice.h"

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>

#include <memory>
#include <vector>

constexpr float releaseThresh = 0.0004f; // -100 dBFS is plenty low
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
            v->state = VoiceState::Recording;
        }
        work.setSize (spec.numChannels, spec.maximumBlockSize, false, false, false);
        wetSum.setSize (spec.numChannels, spec.maximumBlockSize, false, false, false);
        DBG ("DelayVoiceManager::prepare: maxDelaySec: " + std::to_string (maxDelaySec) + " startingDelaySec: " + std::to_string (startingDelaySec));
    }

    DelayVoice* findQuietestPlayingVoice()
    {
        DelayVoice* quietest = nullptr;
        float quietestRMS = 1.0f;
        for (auto& v : voices_)
        {
            if (v->state == VoiceState::Frozen || v->state == VoiceState::FrozenReleasing || v->state == VoiceState::Freezing)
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

    /**
    This won't work because a currently playing voice will have old audio in it's buffer
    Need to do copying or something to get fresh audio into a stolen voice
        Find the quietest playing voice and mark it as Recording.
        If no quietest playing voice is found, return nullptr.
        If a quietest playing voice is found, mark it as Recording and return it.
        If a quietest playing voice is found, mark it as Recording and return it.
     */
    DelayVoice* stealQuietestPlayingVoice()
    {
        auto* quietest = findQuietestPlayingVoice();
        if (quietest)
        {
            quietest->state = VoiceState::Recording;
            quietest->releaseGain = 1.0f;
        }
        else
        {
            DBG ("DelayVoiceManager::stealQuietestPlayingVoice: no quietest playing voice found");
            return nullptr;
        }
        DBG ("DelayVoiceManager::stealQuietestPlayingVoice: quietest " + std::to_string (quietest->id));
        return quietest;
    }

    void onDelayTimeChange (float newDelayTime)
    {
        DelayVoice* v = findOldestRecordingVoice();
        if (!v)
            v = stealQuietestPlayingVoice();
        jassert (v);

        // Increment allocation counter and mark this allocation
        voiceAllocationCounter_++;
        v->recordingAge = voiceAllocationCounter_;
        v->delay.setTargetDelay (newDelayTime);
        v->state = VoiceState::Freezing; // must wait for anchor before freezing
        mostRecentDelayTime_ = newDelayTime;
        DBG ("onDelayTimeChange: froze voice: " + std::to_string (v->id) + " new delay time: " + std::to_string (newDelayTime) + " required blocks before gate: " + std::to_string (v->requiredBlocksBeforeGate) + " rms: " + std::to_string (v->delay.getRMS()));
    }

    void processBlock (juce::AudioBuffer<float>& hostBlock, float baseDelayTime, float feedback, float wetDry)
    {
        static long debugCounter = 0;
        debugCounter++;
        wetSum.clear();
        work.clear();

        if (debugCounter % 300 == 0)
            DBG ("INPUT RMS: " + std::to_string (hostBlock.getRMSLevel (0, 0, hostBlock.getNumSamples())));

        for (auto& v : voices_)
        {

            if (debugCounter % 300 == 0)
                DBG ("Voice " + std::to_string (v->id) + " state " + v->getStateString() + " rms: " + std::to_string (v->delay.getRMS()));

            // ─────────────────── RECORDING ────────────────────
            if (v->state == VoiceState::Recording)
            {
                work.makeCopyOf (hostBlock, true);
                v->delay.processBlock (work);
                continue;
            }

            // ──────────────── PLAYBACK STATES ─────────────────
            if (v->state == VoiceState::Frozen || v->state == VoiceState::FrozenReleasing || v->state == VoiceState::Freezing)
            {
                v->delay.setFeedback (feedback); // all voices have the same feedback, including recording voices
                v->scratch.clear();
                v->delay.processBlock (v->scratch);

                if (v->state == VoiceState::Freezing)
                {
                    if (v->delay.isAnchored())
                    {
                        v->state = VoiceState::Frozen;
                        v->delay.setFrozen (true);

                        // wait 25ms before checking for release, otherwise we might releae too early because the first few blocks might not be audible
                        v->requiredBlocksBeforeGate =
                            static_cast<int> (std::ceil (.025 * sampleRateHz_ / hostBlock.getNumSamples()));
                        v->blocksSinceFrozen = 0;
                        v->releaseGain = 1.0f; // reset release gain to 1.0f
                        DBG ("!!!Voice " + std::to_string (v->id) + " froze, requiredBlocksBeforeGate: " + std::to_string (v->requiredBlocksBeforeGate));
                    }
                    // Mix at unity, need to combine this with the other mix in Frozen state
                    for (int ch = 0; ch < wetSum.getNumChannels(); ++ch)
                        wetSum.addFrom (ch, 0, v->scratch, ch, 0, hostBlock.getNumSamples());
                }

                // Fade-out logic & state transitions
                else if (v->state == VoiceState::Frozen)
                {
                    ++v->blocksSinceFrozen;
                    if (v->blocksSinceFrozen > v->requiredBlocksBeforeGate && v->scratch.getRMSLevel (0, 0, hostBlock.getNumSamples()) < releaseThresh)
                    {
                        DBG ("!!!Voice releasing " + std::to_string (v->id) + " blocksSinceFrozen: " + std::to_string (v->blocksSinceFrozen) + " requiredBlocksBeforeGate: " + std::to_string (v->requiredBlocksBeforeGate));
                        v->state = VoiceState::FrozenReleasing;
                        v->releaseGain = 1.0f;
                    }

                    // Mix at unity
                    for (int ch = 0; ch < wetSum.getNumChannels(); ++ch)
                        wetSum.addFrom (ch, 0, v->scratch, ch, 0, hostBlock.getNumSamples());
                }
                else // FrozenReleasing
                {
                    v->releaseGain -= releaseStep;
                    for (int ch = 0; ch < wetSum.getNumChannels(); ++ch)
                        wetSum.addFromWithRamp (ch, 0, v->scratch.getReadPointer (ch), hostBlock.getNumSamples(), v->releaseGain + releaseStep, v->releaseGain);

                    if (v->releaseGain <= 0.f)
                    {
                        v->state = VoiceState::Recording;
                        v->delay.clear();
                        v->scratch.clear();
                        v->delay.resetToDelay (baseDelayTime);
                        v->delay.setFrozen (false);
                        v->delay.setFeedback (0.0f);
                        DBG ("!!!Voice released " + std::to_string (v->id));
                    }
                }
                if (debugCounter % 300 == 0)
                    DBG ("OUTPUT " + std::to_string (v->id) + " state " + v->getStateString() + " scratch rms: " + std::to_string (v->scratch.getRMSLevel (0, 0, hostBlock.getNumSamples())) + " wetsum rms: " + std::to_string (wetSum.getRMSLevel (0, 0, hostBlock.getNumSamples())));
            }

        }

        // Dry/wet blend
        hostBlock.applyGain (1.0f - wetDry);
        for (int ch = 0; ch < hostBlock.getNumChannels(); ++ch)
            hostBlock.addFrom (ch, 0, wetSum, ch, 0, hostBlock.getNumSamples(), wetDry);
        if (debugCounter % 300 == 0)
        {
            DBG ("DelayVoiceManager::processBlock: wetSum RMS: " + std::to_string (wetSum.getRMSLevel (0, 0, hostBlock.getNumSamples())));
            DBG ("DelayVoiceManager::processBlock: hostBl RMS: " + std::to_string (hostBlock.getRMSLevel (0, 0, hostBlock.getNumSamples())));
        }
    }

    void releaseResources()
    {
        voices_.clear();
    }

    DelayVoice* findOldestRecordingVoice()
    {
        DelayVoice* oldest = nullptr;
        long oldestCounter = std::numeric_limits<long>::max();
        for (auto& v : voices_)
        {
            if (v->state == VoiceState::Recording && v->recordingAge < oldestCounter)
            {
                oldestCounter = v->recordingAge;
                oldest = v.get();
            }
        }
        if (oldest)
            DBG ("DelayVoiceManager::findOldestRecordingVoice: oldest " + std::to_string (oldest->id) + " counter " + std::to_string (oldestCounter));
        return oldest;
    }

private:
    std::vector<std::unique_ptr<DelayVoice>> voices_;
    double sampleRateHz_ = 48000.f;
    long voiceAllocationCounter_ = 0;
    juce::AudioBuffer<float> work;
    juce::AudioBuffer<float> wetSum;
    float mostRecentDelayTime_ = 0.0;
};
