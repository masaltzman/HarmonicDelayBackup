# Harmonic Delay Test Specifications

## 1. Delay Time Calculations

### Time Mode Tests
- Verify base delay time conversion from milliseconds to samples
- Test smoothing of delay time changes
- Validate minimum (10ms) and maximum (8s) time constraints
- Check correct sample rate scaling

### Beat Mode Tests
- Verify correct conversion from beat divisions to time
- Test all standard divisions (4 bars to 1/32)
- Validate dotted note calculations (1.5x multiplier)
- Test triplet calculations
- Verify BPM changes update delay times correctly

## 2. Scale Mapping and Pitch Offset

### Scale Implementation
- Test all scale types (Major, Minor, Pentatonic, etc.)
- Verify correct semitone mapping for each scale
- Test positive and negative parameter values
- Validate octave wrapping behavior

### Pitch Modification
- Verify correct delay time scaling for pitch offsets
- Test edge cases (maximum positive/negative offsets)
- Validate pitch calculation accuracy
- Test scale switching with invalid steps

## 3. Parameter Smoothing

### Block Processing
- Verify pre-calculation of smoothed values
- Test smoothing behavior across block boundaries
- Validate smoothing time parameter
- Test mode switching smoothing

### Edge Cases
- Test extreme parameter changes
- Verify smoothing behavior at minimum/maximum values
- Test rapid parameter changes

## 4. Beat Division Calculations

### Time Conversion
- Test normalized float value mapping (0.25 = quarter note, etc.)
- Verify all division calculations
- Test tempo change handling
- Validate dotted and triplet timing accuracy

## 5. Feedback Path

### Basic Functionality
- Test feedback gain accuracy
- Verify maximum feedback limit (95%)
- Test feedback with varying delay times
- Validate feedback behavior during parameter changes

## 6. Snapshot Buffer Handling

### Initialization
- Test nullptr handling in constructor
- Verify safe behavior with uninitialized buffer
- Test buffer allocation in prepareToPlay
- Validate buffer cleanup

### Thread Safety
- Test concurrent read/write operations
- Verify snapshot reference counting
- Test buffer reallocation safety

## 7. Edge Cases

### Parameter Extremes
- Test minimum and maximum values for all parameters
- Verify behavior at parameter boundaries
- Test rapid parameter changes
- Validate error handling

### Resource Management
- Test memory allocation/deallocation
- Verify proper cleanup of resources
- Test behavior under low memory conditions

### Audio Processing
- Test silence input/output
- Verify DC offset handling
- Test processing with various block sizes
- Validate behavior with extreme audio levels 