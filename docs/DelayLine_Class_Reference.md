# `dsp::DelayLine<SampleType, InterpolationType>` Class Template Reference

**Namespace:** `juce_dsp » processors`

A delay line processor featuring several algorithms for the fractional delay calculation, block processing, and sample-by-sample processing useful when modulating the delay in real time or creating a standard delay effect with feedback.  
**More...**

```cpp
#include <juce_DelayLine.h>
```

## Public Member Functions

```cpp
DelayLine ()
```
> Default constructor.

```cpp
DelayLine (int maximumDelayInSamples)
```
> Constructor.

```cpp
void setDelay (SampleType newDelayInSamples)
```
> Sets the delay in samples.

```cpp
SampleType getDelay () const
```
> Returns the current delay in samples.

```cpp
void prepare (const ProcessSpec &spec)
```
> Initialises the processor.

```cpp
void setMaximumDelayInSamples (int maxDelayInSamples)
```
> Sets a new maximum delay in samples.

```cpp
int getMaximumDelayInSamples () const noexcept
```
> Gets the maximum possible delay in samples.

```cpp
void reset ()
```
> Resets the internal state variables of the processor.

```cpp
void pushSample (int channel, SampleType sample)
```
> Pushes a single sample into one channel of the delay line.

```cpp
SampleType popSample (int channel, SampleType delayInSamples=-1, bool updateReadPointer=true)
```
> Pops a single sample from one channel of the delay line.

```cpp
template<typename ProcessContext>
void process (const ProcessContext &context) noexcept
```
> Processes the input and output samples supplied in the processing context.

---

## Detailed Description

```cpp
template<typename SampleType, typename InterpolationType = DelayLineInterpolationTypes::Linear>
class dsp::DelayLine<SampleType, InterpolationType>
```

A delay line processor featuring several algorithms for the fractional delay calculation, block processing, and sample-by-sample processing useful when modulating the delay in real time or creating a standard delay effect with feedback.

**Note:**  
If you intend to change the delay in real time, you may want to smooth changes to the delay systematically using either a ramp or a low-pass filter.
