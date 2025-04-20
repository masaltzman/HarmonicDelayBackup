
# Harmonic Delay Plugin – High-Level Overview

The Harmonic Delay plugin is a JUCE-based audio effect designed to create musically tuned, tape-style delay effects. Its core idea is to allow the user to set a “base” delay time and then shift that time up or down in semitones (or scale degrees), which dynamically changes the perceived pitch of the delayed signal—emulating a tape delay’s pitch-bending behavior. Below is a concise summary of its purpose and operation:

## Purpose & Concept

### Musical/Tuned Delays
Users can define a primary delay time (either in milliseconds or as a beat division), and then apply a pitch offset in discrete musical steps (chromatic or scale-based).

### Tape-Style Pitch Shifts
Whenever the delay time changes, the buffered audio is read at a new speed, resulting in pitch-bending akin to an analog tape machine.

## Key Controls

- **Base Delay Time**: Specifies the foundational delay time (10 ms to 8 s) or beat division (e.g., 1/4 note, dotted, triplet, etc.).
- **Pitch Offset**: Adjusts the effective delay time to create pitch shifts. Its range is -12 to +12 semitones, and invalid scale steps are disabled in non-chromatic modes.
- **Scale Selector**: Chooses the pitch set (Chromatic, Major, Minor, etc.) that determines which semitone offsets are valid.
- **Mode Toggle**: Switches between Milliseconds mode and Beat Division mode (calculating delay time from the host BPM).
- **Feedback & Mix**: Standard delay feedback (0–95%) and wet/dry blend (0–100%).
- **Ramp Time**: Defines how quickly the delay time transitions when changed, controlling the smoothness of pitch bending.

## Signal Flow Highlights

- **Buffered Delay Line**: Audio is written into a delay buffer. Reads are offset by a user-defined time that may shift dynamically (causing pitch fluctuations).
- **Tape-Style Interpolation**: Changing the read position (for new delay times) in real time creates natural pitch modulation without separate pitch processing.
- **Shared Delay for Both Channels**: At the current design stage, the same delay time and pitch offset are applied across stereo channels.
- **Oversampling**: Audio is upsampled before processing begins, and downsampled just before returning the processed block

## Performance & Concurrency

- **Snapshots Integration**: For safe, lock-free (or minimally locked) allocation and resizing, the delay buffer is managed by a “snapshot” mechanism. This allows reallocation during prepareToPlay() (e.g., on sample-rate changes) without risking audio-thread stalls.
- **Parameter Smoothing**: Key parameters (e.g., delay time, pitch offset) are smoothly ramped to avoid clicks or abrupt changes in the output signal.
