# Putting It All Together

## Initialization:

- In `HarmonicDelayProcessor` constructor, create your AudioProcessorValueTreeState parameters (`baseTime`, `pitchOffset`, etc.).
- Initialize your `Snapshot::Source<DelayBuffer>` with an empty buffer which will be replaced when prepareToPlay is called.

### prepareToPlay(sampleRate, blockSize):

- Allocate a new delay line sized for 8s max.
- Create a new `DelayBuffer`, store it in a `std::shared_ptr`.
- Call `snapshotSource.setValue(...)`.
- `snapshotSource.cleanse()` to discard old buffers.
- Initialize or reset your ramp/smoother objects.

## Processing:

- Each `processBlock`, fetch a `ReadPtr` from the snapshot source.
- Read your APVTS parameters.
- Convert `baseTime` from ms or from beat divisions → seconds.
- Convert `pitchOffset` → final multiplier.
- Multiply `baseTime` by the pitch factor, clamp to [10 ms, 8s].
- Update your smoothed delay-time object.
- Read from and write to the delay buffer accordingly.
- Output wet/dry mix.

## UI:

- Attach each knob/slider to the corresponding APVTS parameter via parameter attachments.
- For the base delay knob, provide two labels for “base time” and “harmonic offset time.”
- On value change of the base knob, force the pitch knob to 0.
