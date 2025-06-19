#include "OversampledTapeDelay.h"

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>

enum class VoiceState { Recording,
    Freezing,
    Frozen,
    FrozenReleasing,
    Available };

struct DelayVoice
{
    OversampledTapeDelay delay;
    VoiceState state { VoiceState::Available };
    juce::AudioBuffer<float> scratch;
    bool recordEnabled = false; // gate for writes
    float releaseGain = 1.f; // fade-out envelope
    int id = 0;
    long blocksSinceFrozen = 0;
    long requiredBlocksBeforeGate = 0;
    float playbackDelayTime = 0.0f;
    long samplesRecorded = 0;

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

    std::string getStateString() const
    {
        switch (state)
        {
            case VoiceState::Available:
                return "Available";
            case VoiceState::Frozen:
                return "Frozen";
            case VoiceState::FrozenReleasing:
                return "FrozenReleasing";
            case VoiceState::Freezing:
                return "Freezing";
            default:
                return "Unknown";
        }
    }
};
