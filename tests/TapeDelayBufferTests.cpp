#define CATCH_CONFIG_MAIN
#include "../source/processor/TapeDelayBuffer.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <cmath>
#include <vector>

// Helper function to generate an impulse
std::vector<float> generateImpulse (size_t length, size_t impulsePosition = 0, float impulseValue = 1.0f)
{
    std::vector<float> buffer (length, 0.0f);
    if (impulsePosition < length)
    {
        buffer[impulsePosition] = impulseValue;
    }
    return buffer;
}

// Helper function to find the peak index in a buffer
size_t findPeakIndex (const std::vector<float>& buffer, float threshold = 0.5f)
{
    float maxVal = 0.0f;
    size_t maxIdx = 0; // Initialize to 0 or some indicator of not found
    bool found = false;
    for (size_t i = 0; i < buffer.size(); ++i)
    {
        // Use absolute value if impulses could be negative, but here they are positive
        if (buffer[i] > maxVal)
        {
            // Check against threshold to only consider significant peaks
            if (buffer[i] > threshold)
            {
                maxVal = buffer[i];
                maxIdx = i;
                found = true;
            }
            else if (!found && buffer[i] > 0.0f && maxVal < buffer[i])
            {
                // If no peak above threshold found yet, track the highest below threshold
                maxVal = buffer[i];
                maxIdx = i;
            }
        }
    }
    // Consider returning an optional or a pair<bool, size_t> in a real scenario
    // For simplicity here, return index 0 if no peak above threshold found
    // but a smaller peak exists, otherwise return the index of the peak above threshold.
    // If buffer is all zero, returns 0.
    return maxIdx;
}

TEST_CASE ("TapeDelayBuffer Tests", "[TapeDelayBuffer]")
{
    const int numChannels = 1;
    const double sampleRate = 44100.0;
    // Make max delay large enough for tests, e.g., 2 seconds
    const double maxDelaySeconds = 2.0;
    const double defaultRampTime = 0.005; // 5 ms default ramp

    // Use Approx for floating point comparisons
    using Catch::Approx;

    SECTION ("Initialization and Clear")
    {
        TapeDelayBuffer buffer (numChannels, maxDelaySeconds, defaultRampTime);
        buffer.prepare (sampleRate);

        // Check initial state (should be roughly zero delay)
        REQUIRE (buffer.measureDelay() == Approx (0.0f).margin (1e-6));

        // Set a delay, process, then clear
        float testDelaySamples = 1000.0f;
        buffer.setTargetDelay (testDelaySamples);
        // Process enough samples for the ramp to potentially finish
        size_t rampSamples = static_cast<size_t> (sampleRate * defaultRampTime); // ≈220
        size_t driftSamples = static_cast<size_t> (testDelaySamples); // 1000
        size_t rampDrift = (rampSamples - 1) / 2; // ≈109

        size_t total = rampSamples + driftSamples + rampDrift + 1;
        for (size_t i = 0; i < total; ++i)
        {
            float in = 0.0f;
            float out = 0.0f;
            const float* inCh[1] = { &in };
            float* outCh[1] = { &out };
            buffer.processFrame(inCh, outCh);
        }

        REQUIRE (buffer.measureDelay() == Approx (testDelaySamples).margin (0.5f));

        for (size_t i = 0; i < total; ++i)
        {
            float in = 0.0f;
            float out = 0.0f;
            const float* inCh[1] = { &in };
            float* outCh[1] = { &out };
            buffer.processFrame(inCh, outCh);
        }
        REQUIRE (buffer.measureDelay() == Approx (testDelaySamples).margin (0.5f));
        // Clear the buffer
        buffer.clear();

        // Check state after clear
        REQUIRE (buffer.measureDelay() == Approx (0.0f).margin (1e-6));
        // Process silence again
        for (size_t i = 0; i < 100; ++i)
        {
            float in = 0.0f;
            float out = 0.0f;
            const float* inCh[1] = { &in };
            float* outCh[1] = { &out };
            buffer.processFrame(inCh, outCh);
            float sample = out;
            REQUIRE (sample == Approx (0.0f).margin (1e-9)); // Should output silence
        }
        REQUIRE (buffer.measureDelay() == Approx (0.0f).margin (1e-6)); // Should still be zero delay
    }

    SECTION ("Simple Fixed Delay Test")
    {
        const float fixedDelaySamples = 512.0f; // An integer delay for simplicity
        REQUIRE (maxDelaySeconds * sampleRate > fixedDelaySamples);

        TapeDelayBuffer buffer (numChannels, maxDelaySeconds, defaultRampTime);
        buffer.prepare (sampleRate);
        buffer.clear(); // Start from a clean state
        buffer.setFeedback (0.0f);
        buffer.setMix (1.0f);

        // Set the target delay immediately
        buffer.setDelayInSamples (fixedDelaySamples);
        REQUIRE (buffer.measureDelay() == Approx (fixedDelaySamples).margin (0.5f));

        // Process enough samples for the smoother to settle *before* the impulse
        // (or rely on re-anchoring, but settling first is safer)
        // For fixed delay starting from 0, rate should be 1 initially,
        // setting target sets bendRatio != 1, but it should stabilize quickly.
        // Let's process ramp time + a bit
        size_t rampSamples = static_cast<size_t> (sampleRate * defaultRampTime);
        for (size_t i = 0; i < rampSamples + 10; ++i)
        {
            float in = 0.0f;
            float out = 0.0f;
            const float* inCh[1] = { &in };
            float* outCh[1] = { &out };
            buffer.processFrame(inCh, outCh);
        }
        // Re-anchor should make it exact after stabilization
        REQUIRE (buffer.measureDelay() == Approx (fixedDelaySamples).margin (0.5f));

        // Prepare input signal (impulse at index 0)
        size_t testDurationSamples = static_cast<size_t> (fixedDelaySamples + 100); // Enough to capture the delayed impulse
        std::vector<float> inputSignal = generateImpulse (testDurationSamples, 0, 1.0f);
        std::vector<float> outputSignal (testDurationSamples);

        // Process the signal
        for (size_t i = 0; i < testDurationSamples; ++i)
        {
            float in = inputSignal[i];
            float out = 0.0f;
            const float* inCh[1] = { &in };
            float* outCh[1] = { &out };
            buffer.processFrame(inCh, outCh);
            outputSignal[i] = out;
        }

        // Find the peak in the output signal
        size_t peakIndex = findPeakIndex (outputSignal);

        // Verify the peak position
        // Because of linear interpolation and potential 1-sample offset in read/write logic,
        // allow a small tolerance around the expected delay time.
        // The impulse written at sample 0 should appear delayed by fixedDelaySamples.
        // So the peak should be at index fixedDelaySamples.
        REQUIRE (static_cast<float> (peakIndex) == Approx (fixedDelaySamples).margin (1.0));

        // Verify peak value (should be close to 1.0, maybe slightly less due to interpolation if delay wasn't perfectly integer relative to read head)
        REQUIRE (outputSignal[peakIndex] == Approx (1.0f).margin (1e-3)); // Allow slight reduction from interpolation

        // Verify silence before and after the peak (within reason)
        for (size_t i = 0; i < peakIndex - 1; ++i)
        {
            REQUIRE (outputSignal[i] == Approx (0.0f).margin (1e-6));
        }
        for (size_t i = peakIndex + 2; i < testDurationSamples; ++i)
        {
            REQUIRE (outputSignal[i] == Approx (0.0f).margin (1e-6));
        }
    }

    SECTION ("Delay Time Halved During Processing")
    {
        const float startDelaySamples = 1024.0f;
        const float endDelaySamples = startDelaySamples / 2.0f; // 512.0f
        const double testRampTime = 0.02; // 20 ms ramp time - make it observable

        REQUIRE (maxDelaySeconds * sampleRate > startDelaySamples);

        TapeDelayBuffer buffer (numChannels, maxDelaySeconds, testRampTime);
        buffer.prepare (sampleRate);
        buffer.clear();
        buffer.setFeedback (0.0f);
        buffer.setMix (1.0f);

        // 1. Settle at the initial delay
        buffer.setDelayInSamples (startDelaySamples);
        size_t initialSettleSamples = static_cast<size_t> (startDelaySamples + 1);
        for (size_t i = 0; i < initialSettleSamples; ++i)
        {
            float in = 0.0f;
            float out = 0.0f;
            const float* inCh[1] = { &in };
            float* outCh[1] = { &out };
            buffer.processFrame(inCh, outCh);
        }
        REQUIRE (buffer.measureDelay() == Approx (startDelaySamples).margin (0.5f)); // Should be settled

        // 2. Prepare input signal (impulse at index 0 of *this processing phase*)
        // We need enough duration to capture the impulse after the delay change.
        // Worst case: if rate went to 0, it would arrive at startDelaySamples.
        // Since rate increases, it arrives sooner. Let's simulate enough time.
        size_t testDurationSamples = static_cast<size_t> (startDelaySamples + sampleRate * testRampTime + 1);
        std::vector<float> inputSignal = generateImpulse (testDurationSamples, 0, 1.0f);
        std::vector<float> outputSignal (testDurationSamples);
        // predicted first non-zero sample
        // Number of samples over which the smoother ramps from rate=1 → rate=0
        // i.e. ceil(sampleRate * rampTimeSeconds)
        const size_t S = static_cast<size_t> (std::ceil (sampleRate * testRampTime));

        // Initial delay gap in samples (the "distance" the read head must travel)
        const float G = startDelaySamples; // e.g. 1024

        // We solve the quadratic
        //   (1/2S)·t² + (1 + 1/2S)·t – G = 0
        // which comes from summing rate[k] = 1 – k/S over k=1…t and setting
        //   ∑ rate[k] = G.
        // Coefficient a = 1/(2S)
        const float a = 1.0f / (2.0f * S);

        // Coefficient b = 1 + 1/(2S)
        const float b = 1.0f + (1.0f / (2.0f * S));

        // Discriminant for the quadratic formula: b² + 4·a·G
        float disc = std::sqrt (b * b + 4 * a * G);

        // Only the positive root makes sense for time t:
        //   t = [–b + sqrt(b² + 4aG)] / (2a)
        float t = (-b + disc) / (2.0f * a);

        // That t is the predicted sample-index at which
        // the read-head's cumulative advance first "catches" G samples of gap.
        float predictedFirstNonZero = t; // ≈ 725.4

        int firstNonZero = -1;
        // 4. Process the impulse and the delay change
        for (size_t i = 0; i < testDurationSamples; ++i)
        {
            float in = inputSignal[i];
            float out = 0.0f;
            const float* inCh[1] = { &in };
            float* outCh[1] = { &out };
            buffer.processFrame(inCh, outCh);
            outputSignal[i] = out;
            if (i == 0)
            {
                buffer.setTargetDelay (endDelaySamples);
            }
            if (outputSignal[i] > 0.0f && firstNonZero == -1)
            {
                firstNonZero = i;
            }
        }

        REQUIRE (firstNonZero == Approx (predictedFirstNonZero).margin (1.0f));
    }

    SECTION ("Ramp Time Verification")
    {
        const float startDelaySamples = 1500.0f;
        const float endDelaySamples = 500.0f;
        const double testRampTime = 0.1; // 100 ms ramp time - make it clearly measurable

        REQUIRE (maxDelaySeconds * sampleRate > startDelaySamples);

        TapeDelayBuffer buffer (numChannels, maxDelaySeconds, testRampTime);
        buffer.prepare (sampleRate);
        buffer.clear();

        // 1. Settle at the initial delay
        buffer.setTargetDelay (startDelaySamples);
        size_t initialSettleSamples = static_cast<size_t> (sampleRate * testRampTime * 1.5); // Settle for 1.5x ramp time
        for (size_t i = 0; i < initialSettleSamples; ++i)
        {
            float in = 0.0f;
            float out = 0.0f;
            const float* inCh[1] = { &in };
            float* outCh[1] = { &out };
            buffer.processFrame(inCh, outCh);
        }
        float delayBeforeChange = buffer.measureDelay();
        REQUIRE (delayBeforeChange == Approx (startDelaySamples).margin (0.5f)); // Should be settled

        // 2. Initiate delay change and record delay over time
        buffer.setTargetDelay (endDelaySamples);
        size_t rampSamples = static_cast<size_t> (sampleRate * testRampTime);
        // Measure for ramp time + a bit more to see settling
        size_t measureDuration = static_cast<size_t> (rampSamples * 1.5);
        std::vector<float> measuredDelays;
        measuredDelays.reserve (measureDuration);

        for (size_t i = 0; i < measureDuration; ++i)
        {
            float in = 0.0f;
            float out = 0.0f;
            const float* inCh[1] = { &in };
            float* outCh[1] = { &out };
            buffer.processFrame(inCh, outCh);
            measuredDelays.push_back (buffer.measureDelay());
        }

        // 3. Verification
        // Check delay around the expected ramp completion time
        REQUIRE (rampSamples > 0);
        REQUIRE (measuredDelays.size() >= rampSamples);

        float delayAtRampTime = measuredDelays[rampSamples - 1]; // Indexing is 0-based

        // JUCE SmoothedValue aims to reach ~99% of the change in rampTimeSeconds
        // exp(-log(9)) is approx 0.11, meaning it reaches 1 - 0.11 = 89%? No, that's alpha.
        // The documentation implies it reaches the target value asymptotically, getting 'close enough' in the specified time.
        // Let's check if it has covered *most* of the range by rampSamples.
        float totalDelayChange = startDelaySamples - endDelaySamples; // Positive since delay decreased
        float delayChangeAtRampTime = startDelaySamples - delayAtRampTime;

        // Expect to have covered a large fraction of the change, e.g., > 90%? Let's test for > 80% to be safe.
        REQUIRE (delayChangeAtRampTime > totalDelayChange * 0.80f);
        // And it should not have overshot significantly (or at all for monotonic smoother)
        REQUIRE (delayAtRampTime >= endDelaySamples); // Assuming delay decreases monotonically

        // Check delay well after ramp time - should be very close to target due to settling and re-anchoring
        float delayAfterRamp = measuredDelays.back(); // Get the last measured delay
        REQUIRE (delayAfterRamp == Approx (endDelaySamples).margin (0.5f)); // Expect close convergence due to re-anchoring

        // Optional: Check that delay was still close to start just after the change began
        REQUIRE (measuredDelays[0] == Approx (startDelaySamples).margin (5.0f)); // Allow some immediate change
    }

    SECTION ("1 sample Delay Test")
    {
        TapeDelayBuffer buffer (numChannels, maxDelaySeconds, defaultRampTime);
        buffer.prepare (sampleRate);
        buffer.clear();
        buffer.setFeedback (0.0f);
        buffer.setMix (1.0f);

        // Set target delay to 0
        buffer.setDelayInSamples (1.0f);

        // Process samples
        size_t testDuration = 200;
        std::vector<float> input (testDuration);
        // Generate a ramp signal
        for (size_t i = 0; i < testDuration; ++i)
        {
            input[i] = static_cast<float> (i) / static_cast<float> (testDuration);
        }
        std::vector<float> output (testDuration);

        // for (size_t i = 0; i < testDuration; ++i)
        // {
        //     output[i] = buffer.processSample (0, input[i]);
        // }

        // With zero delay, output should ideally match input *exactly*.
        // However, read/write order and potential 1-sample internal delay might exist.
        // Let's check if output[i] is very close to input[i] or input[i-1]
        // Since we write then read, output[i] should correspond to input[i] written just before.
        // Let's verify the delay measured is indeed near zero.
        size_t rampSamples = static_cast<size_t> (sampleRate * defaultRampTime);
        for (size_t i = 0; i < rampSamples + 10; ++i)
        { // Let it settle
            float in = 0.0f;
            float out = 0.0f;
            const float* inCh[1] = { &in };
            float* outCh[1] = { &out };
            buffer.processFrame(inCh, outCh);
        }
        REQUIRE (buffer.measureDelay() == Approx (1.0f).margin (0.5f));

        // Re-run processing after settling at 0 delay
        for (size_t i = 0; i < testDuration; ++i)
        {
            float in = input[i];
            float out = 0.0f;
            const float* inCh[1] = { &in };
            float* outCh[1] = { &out };
            buffer.processFrame(inCh, outCh);
            output[i] = out;
        }

        // Check output matches input closely. Due to read/write order,
        // the sample read might be the one *just written*.
        for (size_t i = 1; i < testDuration; ++i)
        {
            // The read happens *after* the write for the current step 'i'.
            // The read head position is calculated *before* the read.
            // If delay is 0, read head should be exactly where write head is *before* write.
            // So, it should read the sample written N samples ago, where N=bufferSize.
            // Let's re-read the code:
            // 1. Write input[i] at writeHead_
            // 2. Increment writeHead_
            // 3. Read from readHead_ (interpolated)
            // 4. Advance readHead_ towards writeHead_ - targetDelaySamples_
            // If targetDelaySamples_ is 0, readHead_ advances to track writeHead_.
            // After settling, readHead_ should be approx writeHead_.
            // So, reading at readHead_ (which equals writeHead_ before write) reads the oldest sample.
            // This seems wrong for "zero delay". Zero delay usually means direct passthrough.

            // Let's reconsider the re-anchoring and setDelayInSamples:
            // setDelayInSamples sets readHead_ = writeHead_ - delaySamples.
            // If delaySamples = 0, readHead_ = writeHead_.
            // In processSample:
            // - Write sample S to buffer[writeHead_]
            // - writeHead_ becomes (writeHead_ + 1)
            // - Read from buffer[readHead_] (which equals old writeHead_) -> Reads S
            // - Advance readHead_ by rate (~1.0). readHead_ becomes old writeHead_ + 1 (approx new writeHead_)
            // So, output[i] should indeed be very close to input[i].

            REQUIRE (output[i] == Approx (input[i-1]).margin (1e-6));
        }
    }

    // Note: Testing multi-channel would involve running processSample for each channel
    // and verifying independence or expected stereo behavior if processing was linked.
    // The current implementation processes channels independently based on the `channel` arg.
    // A simple test could write an impulse to channel 0, silence to channel 1, and check
    // channel 1 remains silent, while channel 0 has the delayed impulse.
    SECTION ("Multi-channel Independence")
    {
        const int numChannelsMulti = 2;
        TapeDelayBuffer buffer (numChannelsMulti, maxDelaySeconds, defaultRampTime);
        buffer.prepare (sampleRate);
        buffer.clear();
        buffer.setFeedback (0.0f);
        buffer.setMix (1.0f);

        const float fixedDelaySamples = 256.0f;
        buffer.setTargetDelay (fixedDelaySamples);

        // wait for delay to settle
        size_t rampSamples = static_cast<size_t> (sampleRate * defaultRampTime);
        for (size_t i = 0; i < rampSamples + 150; ++i)
        {
            float inL = 0.0f, inR = 0.0f;
            float outL = 0.0f, outR = 0.0f;
            const float* inCh[2] = { &inL, &inR };
            float* outCh[2] = { &outL, &outR };
            buffer.processFrame(inCh, outCh);
        }
        REQUIRE (buffer.measureDelay() == Approx (fixedDelaySamples).margin (0.5f));

        size_t testDurationSamples = static_cast<size_t> (fixedDelaySamples + 100);
        std::vector<float> inputSignalL = generateImpulse (testDurationSamples, 0, 1.0f); // Impulse on L
        std::vector<float> inputSignalR (testDurationSamples, 0.0f); // Silence on R
        std::vector<float> outputSignalL (testDurationSamples);
        std::vector<float> outputSignalR (testDurationSamples);

        // Process stereo
        for (size_t i = 0; i < testDurationSamples; ++i)
        {
            float inL = inputSignalL[i];
            float inR = inputSignalR[i];
            float outL = 0.0f, outR = 0.0f;
            const float* inCh[2] = { &inL, &inR };
            float* outCh[2] = { &outL, &outR };
            buffer.processFrame(inCh, outCh);
            outputSignalL[i] = outL;
            outputSignalR[i] = outR;
        }

        // Verify Channel L (delayed impulse)
        size_t peakIndexL = findPeakIndex (outputSignalL);
        REQUIRE (static_cast<float> (peakIndexL) == Approx (fixedDelaySamples).margin (1.0));
        REQUIRE (outputSignalL[peakIndexL] == Approx (1.0f).margin (1e-3));

        // Verify Channel R (should remain silent)
        size_t peakIndexR = findPeakIndex (outputSignalR, 0.001f); // Use low threshold for silence check
        float maxROutput = 0.0f;
        for (float sample : outputSignalR)
            maxROutput = std::max (maxROutput, std::abs (sample));
        REQUIRE (maxROutput == Approx (0.0f).margin (1e-9));
        // Also check that the peak index calculation didn't find a spurious peak
        if (maxROutput > 1e-9)
        { // Only check index if not perfectly silent
            REQUIRE (outputSignalR[peakIndexR] < 0.01f); // Ensure any found "peak" is tiny noise
        }
    }

} // End TEST_CASE TapeDelayBuffer Tests
