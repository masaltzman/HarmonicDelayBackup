## ✅ Implementation Plan: Harmonic Delay Plugin (v1)

**1. Project Setup & Scaffolding**

*   Create a new JUCE Audio Plugin project
*   Add your Snapshots header-only library to the project
*   Organize project folders:
    *   `source/DSP/` → for delay and utility DSP classes
    *   `source/UI/` → for editor + custom components if needed
    *   `source/Params/` → for parameter IDs + scale logic
    *   `source/Utils/` → for scale/pitch mapping class

**2. Parameter Definitions (Processor Side)**

*   File: `PluginProcessor.h` / `.cpp`
*   Create `AudioProcessorValueTreeState` and define parameters:
    *   **Delay Time:** `delayTime`, range 10ms–8s (or beat division)
    *   **Pitch Offset:** `pitchOffset`, -24 to +24
    *   **Mode Toggle:** `mode`, enum `{ Time, BeatDivision }`
    *   **Scale Select:** `scale`, choices (Chromatic, Major, Minor, etc.)
    *   **Mix:** `mix`, 0–100%
    *   **Feedback:** `feedback`, 0–100%
    *   **Ramp Time:** `rampTime`, in seconds
*   Use `NormalisableRange` with skew on delay time (when in time mode)
*   Use custom value-to-text functions to show beat divisions / semitones
*   Implement `getStateInformation` and `setStateInformation` for saving state

**3. Scale-Pitch Mapping Utility**

*   File: `ScaleMapper.h`
*   Create a class `ScaleMapper` with:
    *   `void setScale(ScaleType)` – handles internal scale definition
    *   `int getSemitoneOffset(int degree)` – maps degree to semitone offset
    *   `int getPitchOffset(float normalizedValue)` – maps knob to actual offset
*   Support for:
    *   Chromatic (direct semitone)
    *   Major, Minor, Pentatonic, etc.
*   Prepare for future scale extension (use data-driven definitions)

**4. Delay Engine**

*   Files: `HarmonicDelay.h` / `.cpp`
*   Wrap `juce::dsp::DelayLine<float>` into `DelayLineWrapper`
    *   Resizable
    *   Supports read/write
    *   Uses `Snapshots::Source<std::unique_ptr<DelayLineWrapper>>`
    *   Supports deferred swapping on `prepareToPlay()`
*   Implement ramping:
    *   `SmoothedValue<float>` or custom linear interpolation
    *   Applied on all delay time changes (base or pitch)
    *   Triggered by param changes or tempo changes
*   Tape-style pitch handling:
    *   Delay time modulates pitch naturally via `DelayLine`
    *   Smooth interpolation gives pitch glide

**5. Tempo Sync & Beat Division Conversion**

*   File: `HarmonicDelayProcessor.cpp`
*   Add `getBpmFromHost()` utility (fallback to 120.0 if host not running)
*   When in beat division mode:
    *   Convert selected division to seconds
    *   Multiply by `60.0 / BPM`
    *   Store as base delay time
*   Update delay time on every `processBlock()` call if:
    *   Delay time knob changed
    *   Mode changed
    *   Host BPM changed (query host)

**6. Audio Processing**

*   File: `HarmonicDelayProcessor::processBlock()`
*   For each channel:
    *   Read sample from delay buffer at `baseTime + pitchOffset` position
    *   Apply tape-style interpolation
    *   Write current input sample + feedback to buffer
    *   Mix dry/wet output
*   Interpolation smoothing:
    *   Use current smoothed delay time for read head
    *   Update ramp if param change detected
*   Ensure stereo operation with same parameters per channel

**7. UI Editor**

*   Files: `PluginEditor.h` / `.cpp`
*   Add sliders for:
    *   Delay Time
    *   Pitch
    *   Feedback
    *   Mix
    *   Ramp Time
*   Add ComboBox for:
    *   Scale selection
*   Add ToggleButton for:
    *   Time vs. Beat Division mode
*   Custom labels:
    *   Label above Delay Time knob → “Base Delay Time”
    *   Label below Delay Time knob → “Harmonic Delay Time” (derived)
*   Use `AudioProcessorValueTreeState::SliderAttachment` etc. for all controls

**8. Lifecycle: prepareToPlay(), releaseResources()**

*   In `prepareToPlay()`:
    *   Create and wrap new `DelayLineWrapper`
    *   Use `Snapshots::Source::set()` to safely update on audio thread
    *   Resample old buffer data if needed
*   In `releaseResources()`:
    *   Let `Snapshots::Source` handle cleanup via `cleanse()`

**9. Testing and Edge Cases**

*   Ensure delay time clamped between 10ms and 8s after pitch offset
*   Test with slow ramp time and fast tempo changes
*   Verify thread safety during host sample rate change
*   Verify stereo and mono compatibility

## ✅ First Milestone: MVP Checklist

*   AudioProcessor with delay engine + tempo sync
*   UI with knobs, labels, and beat division mode
*   Tape-style pitch interpolation works
*   Fully functional parameter handling + automation support
*   Safe sample-rate reallocation using Snapshots