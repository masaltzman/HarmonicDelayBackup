
# JUCE: AudioProcessorValueTreeState

This class contains a ValueTree that is used to manage an AudioProcessor's entire state.

It has its own internal class of parameter object that is linked to values within its ValueTree, and which are each identified by a string ID.

You can get access to the underlying ValueTree object via the `state` member variable, so you can add extra properties to it as necessary.

It also provides some utility child classes for connecting parameters directly to GUI controls like sliders.

The favoured constructor of this class takes a collection of `RangedAudioParameters` or `AudioProcessorParameterGroups` of `RangedAudioParameters` and adds them to the attached `AudioProcessor` directly.

> **Deprecated usage**:
>
> 1. Create an `AudioProcessorValueTreeState`, and give it some parameters using `createAndAddParameter()`.
> 2. Initialise the `state` member variable with a type name.
>
> The deprecated constructor will be removed from the API in a future version of JUCE!

---

## Classes

- **ButtonAttachment**  
  An object that maintains a connection between a `Button` and a parameter in an `AudioProcessorValueTreeState`.

- **ComboBoxAttachment**  
  An object that maintains a connection between a `ComboBox` and a parameter in an `AudioProcessorValueTreeState`.

- **Listener**  
  A listener class that can be attached to an `AudioProcessorValueTreeState`.

- **Parameter**  
  A parameter class that maintains backwards compatibility with deprecated `AudioProcessorValueTreeState` functionality.

- **ParameterLayout**  
  A class to contain a set of `RangedAudioParameters` and `AudioProcessorParameterGroups` containing `RangedAudioParameters`.

- **SliderAttachment**  
  An object that maintains a connection between a `Slider` and a parameter in an `AudioProcessorValueTreeState`.

---

## Public Member Functions

- `AudioProcessorValueTreeState(AudioProcessor &processorToConnectTo, UndoManager *undoManagerToUse, const Identifier &valueTreeType, ParameterLayout parameterLayout)`  
  Creates a state object for a given processor and sets up all the parameters that will control that processor.

- `AudioProcessorValueTreeState(AudioProcessor &processorToConnectTo, UndoManager *undoManagerToUse)`  
  **(Deprecated)** This constructor will be removed in a future version of JUCE.

- `~AudioProcessorValueTreeState()`  
  Destructor.

- `RangedAudioParameter* createAndAddParameter(std::unique_ptr<RangedAudioParameter> parameter)`  
  Adds a parameter to the attached `AudioProcessor`, managed by this object.

- `RangedAudioParameter* getParameter(StringRef parameterID) const noexcept`  
  Returns a parameter by its ID string.

- `std::atomic<float>* getRawParameterValue(StringRef parameterID) const noexcept`  
  Returns a pointer to the floating point representation of a parameter.

- `void addParameterListener(StringRef parameterID, Listener *listener)`  
  Attaches a callback to a parameter.

- `void removeParameterListener(StringRef parameterID, Listener *listener)`  
  Removes a callback added with `addParameterCallback()`.

- `Value getParameterAsValue(StringRef parameterID) const`  
  Returns a `Value` object that can be used to control a parameter.

- `NormalisableRange<float> getParameterRange(StringRef parameterID) const noexcept`  
  Returns the range set when the parameter was created.

- `ValueTree copyState()`  
  Returns a copy of the state value tree.

- `void replaceState(const ValueTree &newState)`  
  Replaces the state value tree.

---

## Public Attributes

- `AudioProcessor & processor`  
  A reference to the processor associated with this state.

- `ValueTree state`  
  The state of the entire processor.

- `UndoManager* const undoManager`  
  Provides access to the undo manager used by this object.
