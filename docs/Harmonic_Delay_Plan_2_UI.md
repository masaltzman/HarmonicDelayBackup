# 3. UI / Editor

## Knobs and Labels

### Base Delay Knob:
- Shows either milliseconds or beat divisions.
- Two labels above/below it to display:
  - **Base time** (the raw parameter).
  - **“Harmonic” time** – This is baseTime + offsetTime once the pitch knob offset is taken into account.
- When the user turns this knob, if it changes, the pitch offset automatically resets to 0  
  (`pitchOffsetParameter->setValueNotifyingHost(0.0f)`).

### Pitch Knob:
- Labeled from -12 to +12 with 0 at the center
- UI must disable or grey out the non-scale steps if scaleType is anything other than chromatic.

### Feedback Knob

### Mix Knob

### Time Ramp Knob (0.01s to 1.0s)

### Mode Toggle
- A button or switch for seconds vs. beat divisions.

### Scale Selector
- A combo box or drop-down listing all scale types.

## Discrete Handling for Pitch
- You can make a custom slider that only allows valid steps.
- For example, if the user picks “Major,” only allow them to land on steps that correspond to major scale intervals.
- One approach: override `Slider::snapValue` or use a discrete parameter with an array of valid steps.

## Visual Feedback
Each label for the base knob would show:
- Label 1: e.g. “400 ms” (base)
- Label 2: e.g. “480 ms” (harmonic offset)
- If pitch offset is 0, then both labels show the same value.
