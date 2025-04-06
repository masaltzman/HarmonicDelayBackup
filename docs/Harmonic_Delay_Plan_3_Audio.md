# 4. DSP Flow in processBlock

## Fetch Snapshot
```cpp
auto delayBufferReadPtr = delayBufferSnapshotSource.get();
if (!delayBufferReadPtr)
    return; // Early return if buffer not initialized
```
- Always check for nullptr before using the buffer
- Initial buffer in constructor will be nullptr
- Buffer only becomes valid after prepareToPlay

## Pre-calculate Smoothed Values
- At the start of each block:
  1. Calculate target delay time from current parameters
  2. If in beat mode, convert from beat division to seconds using host BPM
  3. Apply pitch offset scaling to get final target delay time
  4. Update smoothed value object with new target
  5. Pre-calculate array of smoothed values for the block

## Compute Effective Delay Time
- Get the current "base time" parameter.
- If `modeToggle == 0` (Seconds mode), just read the float in ms or s.
- If `modeToggle == 1` (Beat mode), calculate the time in seconds from the host BPM.
  - Example: If BPM = 60 and base knob is 1/4, that's 1 second.

- Get the pitch offset. Convert that offset to the time "stretch":
  - For every semitone up or down, multiply the delay time by `2^(offset/12)`.
  - Example: Base time = 400 ms, pitch offset = -3  
    → new time = 400 ms * `2^(-3/12)` ≈ 400 * 0.79 = 316 ms

> Note: If -3 semitones yields 480 ms from 400 ms, that implies the opposite ratio:  
> Negative offset are defined as increasing time.

- Suggested formula:  
  `effectiveTime = baseTime * 2^(-pitchOffset / 12.f)`  

## Clamp the Effective Delay Time
- Enforce a min of 10 ms, max of 8 seconds.
- Clamp if pitch scaling pushes it out of that range.

## Smooth or Ramp the Delay Time
- Use your ramp logic:  
  Gradually transition from the old delay time to the new over 0.01–1.0 second using a juce::SmoothedValue

- `DelayLine` has built-in interpolation for non-integer positions.

## Read / Write
For each channel:
- write samples from the processBlock input buffer using DelayLine::pushSample
- read with popSample
- Apply feedback:  
  for example:
  ```
  float dry = currentSample;  // The original input sample
  float delayed = delayLine.popSample(channel); // Retrieve the delayed sample
  float feedbackSignal = delayed * feedbackAmount; // Scale the delayed sample
  float output = dry + feedbackSignal;  // Mix dry and feedback signals
  delayLine.pushSample(channel, output); // Push the mixed sample back into the delay line
  ```
- Output the "delayedSample" as wet, plus direct input as dry.

## Tape-Style Pitch Bending
- Real-time delay time changes cause pitch bending via `dsp::DelayLine`.
- This creates the "tape" style effect.

# 5. Time & Pitch Smoothing / Interpolation Logic

### Single Smoothing Path
- Maintain one SmoothedValue<float> for the final computed delay time
- All changes (parameter adjustments, mode switches, pitch modifications) flow through this single smoother
- The smoothing window is controlled by the timeRamp parameter (0.25s default)

### Block Processing
- Calculate all smoothed values at block start
- Store in a temporary array for use during sample processing
- This preparation enables future optimization for block-based delay line processing

### Mode Transitions
- When switching between time/beat modes:
  1. Calculate new target delay time in the new mode
  2. Smooth from current delay time to new target
  3. Use the same smoothing behavior as regular parameter changes

## Time Ramp

- Store a `SmoothedValue<float>` for the current delay time in samples (or ms).
- Each audio block, update the smoothed value toward the new "target" (the base + pitch offset).
- The ramp length is read from your `timeRamp` parameter. If that parameter is 0.5s, you set the smoothing window for half a second.
- Use the smoothed result for indexing into the delay buffer.

## Pitch Offset

Because you'll recalculate effective time from pitch offset you will recompute the time from the pitch offset, then rely on the "time ramp."

# 6. Snapshot Usage in prepareToPlay

## When prepareToPlay is called

- Allocate a new `DelayBuffer` sized for `maxDelayTime = 8s` at the new sample rate (i.e., `8 * sampleRate` samples).
- Copy or resample the old buffer data if you'd like to preserve the existing echo tail.
- Then call `delayBufferSource.setValue(std::make_shared<DelayBuffer>(...))`.
- Call `delayBufferSource.cleanse()` to free old wrappers that no one's referencing.

## No Reallocation on Knob Changes

- The existing buffer size (for 8 seconds max) is big enough for any user change.
- So no dynamic reallocation needed at run-time outside of sample rate changes.

# 7. Edge Cases & Testing

## Min/Max Delay Times

- Make sure you clamp after applying pitch offset, so you never go below 10 ms or above 8 seconds.

## Resizing / Re-sampling

- If the host changes sample rate, prepareToPlay will be called and a new DelayBuffer will be allocated while the old one may might stil be active inside processBlock on the audio thread. We will not try to resample/preserve the samples in the DelayBuffer when transitioning to a new one

## Beat Division

- Confirm that at edge cases (like 4 bars at 200 BPM) your time doesn't exceed 8 seconds.
- 4 bars at 200 BPM is `4 * (60/200 * 4) = 4 * 1.2 = 4.8s`, which is still below 8s so it's fine, but keep an eye on possible edge BPM.

## Thread Safety

- Always use the snapshot pointer in `processBlock`, never the raw pointer.
