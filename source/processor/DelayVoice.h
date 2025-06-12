#include "OversampledTapeDelay.h"

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>

enum class VoiceState { Freezing,
    Frozen,
    FrozenReleasing,
    Recording };

struct DelayVoice
{
    OversampledTapeDelay delay;
    VoiceState state { VoiceState::Recording };
    juce::AudioBuffer<float> scratch;
    bool recordEnabled = false; // gate for writes
    float releaseGain = 1.f; // fade-out envelope
    int id = 0;
    long recordingAge = 0;
    long blocksSinceFrozen = 0;
    long requiredBlocksBeforeGate = 0;

    DelayVoice (int ch, float maxSec, size_t osFactor, double rampSec)
        : delay (ch, maxSec, osFactor, rampSec) {}

    void prepare (const juce::dsp::ProcessSpec& spec)
    {
        delay.prepare (spec);
        scratch.setSize ((int) spec.numChannels,
            (int) spec.maximumBlockSize,
            false,
            false,
            true);
    }

    bool rampComplete() const
    {
        return delay.isRampComplete();
    }

    float getRMS() const
    {
        return delay.getRMS();
    }

    std::string getStateString() const
    {
        switch (state)
        {
            case VoiceState::Recording: return "Recording";
            case VoiceState::Frozen: return "Frozen";
            case VoiceState::FrozenReleasing: return "FrozenReleasing";
            default: return "Unknown";
        }
    }
};
