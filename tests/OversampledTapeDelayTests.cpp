// test_OversampledTapeDelay.cpp

#include "../source/processor/OversampledTapeDelay.h"
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>

TEST_CASE("OversampledTapeDelay delivers same behaviour as TapeDelayBuffer when factor=1", "[OversampledTape]") {
    constexpr int    numChannels     = 1;
    constexpr size_t maxDelaySeconds = 1;
    constexpr size_t factor          = 1;                // no oversampling
    OversampledTapeDelay D(numChannels, maxDelaySeconds, factor);

    juce::dsp::ProcessSpec spec;
    spec.sampleRate       = 48000.0;
    spec.maximumBlockSize = 1;                          // one sample at a time
    spec.numChannels      = static_cast<uint32_t>(numChannels);
    D.prepare(spec);
    float hostDelayTime = 0.01f;
    size_t hostDelayInSamples = static_cast<size_t>(hostDelayTime * spec.sampleRate);
    DBG ("hostDelayInSamples: " << hostDelayInSamples);
    D.setDelayInSamples(static_cast<float>(hostDelayInSamples));
    juce::AudioBuffer<float> buffer(numChannels, 1);
    buffer.clear();
    D.setMix(1.0f);
    D.setFeedback(0.0f);

    REQUIRE(D.measureDelay() == Catch::Approx(hostDelayInSamples));

    buffer.clear();
    // drive hostDelay samples; the very first sample is an impulse
    for (size_t i = 0; i < hostDelayInSamples; ++i) {
        buffer.clear();
        if (i == 0) buffer.setSample(0, 0, 1.0f);
        D.processBlock(buffer);
        REQUIRE(buffer.getSample(0, 0) == Catch::Approx(0.0f));
    }

    // next sample should carry our impulse
    buffer.clear();
    D.processBlock(buffer);
    REQUIRE(buffer.getSample(0, 0) == Catch::Approx(1.0f));
}
