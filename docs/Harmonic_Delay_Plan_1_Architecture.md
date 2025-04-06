
# Harmonic Delay Plugin Architecture

## 1. Data Structures and Classes

### DelayBuffer / Snapshots Integration

`DelayBuffer` holds a two channel `juce::dsp::DelayLine<float>` 

Wrap this `DelayBuffer` inside a `Snapshot::Source<DelayBuffer>` so you can reallocate or resize the buffer safely in `prepareToPlay()` while the audio thread uses a `Snapshot::ReadPtr<DelayBuffer>`.

This allows safe concurrency: the audio thread fetches a snapshot (which is lock-free aside from an atomic ref count), and the reallocation or destruction of old buffers is deferred.

### HarmonicDelayProcessor

Your main `AudioProcessor` subclass.

Owns `Snapshot::Source<DelayBuffer>`, the `AudioProcessorValueTreeState` (APVTS) for parameters, and the ramp/smoother objects for parameter changes.

### Parameter Smoothing

Store time-related parameters (base delay time and “harmonic” offset) in a smoothed-value structure so that changes are interpolated. Use JUCE’s `SmoothedValue<float>` for ramping from previous values to new values.


## 2. Parameter Setup in AudioProcessorValueTreeState

Create parameters via `AudioProcessorValueTreeState::createParameter` for each:

### Base Delay Time

- **Parameter ID**: `"baseTime"`
- **Range**:
  - Time Mode: 10 ms up to 8000 ms
  - Beat Division Mode: enumerated positions for 4 bars, 2 bars, 1 bar, 1/2, 1/4, 1/8, 1/16, 1/32 (plus dotted and triplet variants)
- **Skew**: 200.0f when in time mode (helps with finer control at lower times).
- **Display / Custom**: This single parameter may need to hold both “time in seconds” or discrete “beat divisions” depending on `modeToggle`.

When `modeToggle` changes, you can reinterpret or clamp the parameter if necessary.

### Pitch Offset

- **Parameter ID**: `"pitchOffset"`
- **Range**: -12 to +12
- **Step**: 1 semitone (or 25 total steps)
- **Behavior**:
  - Chromatic Mode: all steps are valid.
  - Scale Mode: only certain steps are valid, while others should be “greyed out.” In practice, you can still store them in the parameter but disallow them in the UI. Or, store them and skip them in the UI (e.g., a custom slider that physically won’t let you land on them).
  - Reset to 0 whenever the user changes the base delay knob.

### Scale Select

- **Parameter ID**: `"scaleType"`
- **Choices**: `"Chromatic"`, `"Major"`, `"Minor"`, `"Major Pentatonic"`, `"Minor Pentatonic"`, …

This will drive logic that determines which pitch steps (-12..+12) are valid or greyed out.

### Mode Toggle

- **Parameter ID**: `"timeMode"`
- **Description**: Binary choice for (0) Seconds or (1) Beat divisions.

The plugin will recalculate delay time in seconds if in beat division mode (read from the host’s BPM each `processBlock`).

### Feedback

- **Parameter ID**: `"feedback"`
- **Range**: 0% to 95% (0.0 to 0.95 in internal float representation).
- **Note**: The maximum is 95% to avoid infinite runaway.

### Wet/Dry Mix

- **Parameter ID**: `"wetDryMix"`
- **Range**: 0–100% (0.0 to 1.0 internally).

### Interpolation Ramp Time

- **Parameter ID**: `"timeRamp"`
- **Range**: 0.01s to 1.0s
- **Usage**: Defines how quickly your delay time transitions from one setting to the next.
