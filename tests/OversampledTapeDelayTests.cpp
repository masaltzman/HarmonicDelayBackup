// test_OversampledTapeDelay.cpp

#include "../source/processor/OversampledTapeDelay.h"
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>

// helper to run one block through the delay
static void runBlock (OversampledTapeDelay& delay,
    juce::AudioBuffer<float>& buf,
    double sampleRate = 48000.0)
{
    juce::dsp::ProcessSpec spec;
    spec.sampleRate = sampleRate;
    spec.maximumBlockSize = (juce::uint32) buf.getNumSamples();
    spec.numChannels = (juce::uint32) buf.getNumChannels();

    delay.prepare (spec);
    delay.processBlock (buf);
}

TEST_CASE ("Impulse spike", "[OversampledTapeDelay]")
{
    DBG ("!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!Impulse spike");
    constexpr int numChannels = 1;
    constexpr size_t maxDelaySamples = 0;
    constexpr double sampleRate = 48000.0;
    const int blockSize = 64;
    const int N = 1;
    const int someCount = 10;
    const int groupDelay = 0; // need to measure this first

    OversampledTapeDelay delay (numChannels, maxDelaySamples);
    juce::AudioBuffer<float> buffer (numChannels, blockSize);
    buffer.clear();
    buffer.setSample (0, 0, 1.0f); // one impulse at t=0
    // delay.setFeedback (0.0f); // no feedback
    juce::dsp::ProcessSpec spec;
    spec.sampleRate = sampleRate;
    spec.maximumBlockSize = (juce::uint32) buffer.getNumSamples();
    spec.numChannels = (juce::uint32) buffer.getNumChannels();
    delay.prepare (spec);
    delay.setDelayInSamples (N); // integer N ≥ 1

    // process block by block until the delay “echo” falls inside your output window
    for (int block = 0; block < someCount; ++block)
        delay.processBlock (buffer);

    // now the only non‑zero sample should be at index N (plus any group delay)
    REQUIRE (std::fabs (buffer.getSample (0, N + groupDelay) - 1.0f) < 1e-6);
    for (int i = 0; i < blockSize; ++i)
        if (i != N + groupDelay)
            REQUIRE (std::fabs (buffer.getSample (0, i)) < 1e-6);
}

// TEST_CASE ("One‑sample host delay (impulse)", "[OversampledTapeDelay]")
// {
//     DBG ("!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!One‑sample host delay (impulse)");
//     constexpr int numChannels = 1;
//     constexpr size_t maxDelaySamples = 48000;
//     constexpr double sampleRate = 48000.0;
//     const int blockSize = 10;

//     OversampledTapeDelay delay (numChannels, maxDelaySamples);
//     juce::AudioBuffer<float> buffer (numChannels, blockSize);
//     buffer.clear();
//     // place an impulse at sample 0
//     buffer.setSample (0, 0, 1.0f);

//     // set a 1‑sample host delay: delaySeconds = 1/sampleRate
//     delay.setDelay (float (1.0 / sampleRate));

//     runBlock (delay, buffer, sampleRate);

//     // first sample still zero (hasn't yet come out of the delay line)
//     REQUIRE (buffer.getSample (0, 0) == Catch::Approx (0.0f));
//     // second sample is our impulse
//     REQUIRE (buffer.getSample (0, 1) == Catch::Approx (1.0f));
//     // everywhere else is zero
//     for (int i = 2; i < blockSize; ++i)
//         REQUIRE (buffer.getSample (0, i) == Catch::Approx (0.0f));
// }

// TEST_CASE ("Two‑sample host delay (impulse)", "[OversampledTapeDelay]")
// {
//     DBG ("!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!Two‑sample host delay (impulse)");
//     constexpr int numChannels = 1;
//     constexpr size_t maxDelaySamples = 48000;
//     constexpr double sampleRate = 48000.0;
//     const int blockSize = 10;

//     OversampledTapeDelay delay (numChannels, maxDelaySamples);
//     juce::AudioBuffer<float> buffer (numChannels, blockSize);
//     buffer.clear();

//     buffer.setSample (0, 0, 1.0f);
//     // 2‑sample delay: 2 / sampleRate seconds
//     delay.setDelay (float (2.0 / sampleRate));

//     runBlock (delay, buffer, sampleRate);

//     REQUIRE (buffer.getSample (0, 0) == Catch::Approx (0.0f));
//     REQUIRE (buffer.getSample (0, 1) == Catch::Approx (0.0f));
//     REQUIRE (buffer.getSample (0, 2) == Catch::Approx (1.0f));
//     for (int i = 3; i < blockSize; ++i)
//         REQUIRE (buffer.getSample (0, i) == Catch::Approx (0.0f));
// }
