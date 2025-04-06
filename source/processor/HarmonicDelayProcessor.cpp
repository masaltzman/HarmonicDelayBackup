#include "HarmonicDelayProcessor.h"
#include "DelayBuffer.h"
#include "../ui/HarmonicDelayEditor.h"

namespace
{
    // Parameter IDs
    const juce::String baseTimeID = "baseTime";
    const juce::String pitchOffsetID = "pitchOffset";
    const juce::String scaleTypeID = "scaleType";
    const juce::String timeModeID = "timeMode";
    const juce::String feedbackID = "feedback";
    const juce::String wetDryMixID = "wetDryMix";
    const juce::String timeRampID = "timeRamp";
    
    // Default values
    constexpr float defaultBaseTime = 0.2f;  // 200ms
    constexpr float defaultFeedback = 0.0f;
    constexpr float defaultWetDry = 0.5f;    // 50/50
    constexpr float defaultTimeRamp = 0.25f; // 250ms
    
    // Limits
    constexpr float minDelayMs = 10.0f;
    constexpr float maxDelaySeconds = 8.0f;
}

//==============================================================================
juce::AudioProcessorValueTreeState::ParameterLayout HarmonicDelayProcessor::createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    
    // Base Time (in seconds or beat divisions)
    auto baseTime = std::make_unique<juce::AudioParameterFloat>(
        baseTimeID, "Base Time",
        juce::NormalisableRange<float>(minDelayMs * 0.001f, maxDelaySeconds, 0.001f, 0.3f),
        defaultBaseTime,
        juce::AudioParameterFloatAttributes().withLabel("s"));
    
    // Pitch Offset (-12 to +12 semitones)
    auto pitchOffset = std::make_unique<juce::AudioParameterInt>(
        pitchOffsetID, "Pitch Offset",
        -12, 12, 0);
    
    // Scale Type
    auto scaleType = std::make_unique<juce::AudioParameterChoice>(
        scaleTypeID, "Scale",
        juce::StringArray { "Chromatic", "Major", "Minor", "Major Pentatonic", "Minor Pentatonic" },
        0);
    
    // Time Mode (Seconds vs Beat Division)
    auto timeMode = std::make_unique<juce::AudioParameterBool>(
        timeModeID, "Time Mode",
        false); // false = seconds, true = beat divisions
    
    // Feedback (0-95%)
    auto feedback = std::make_unique<juce::AudioParameterFloat>(
        feedbackID, "Feedback",
        juce::NormalisableRange<float>(0.0f, 0.95f),
        defaultFeedback,
        juce::AudioParameterFloatAttributes().withLabel("%"));
    
    // Wet/Dry Mix (0-100%)
    auto wetDryMix = std::make_unique<juce::AudioParameterFloat>(
        wetDryMixID, "Mix",
        juce::NormalisableRange<float>(0.0f, 1.0f),
        defaultWetDry,
        juce::AudioParameterFloatAttributes().withLabel("%"));
    
    // Time Ramp (smoothing time)
    auto timeRamp = std::make_unique<juce::AudioParameterFloat>(
        timeRampID, "Time Ramp",
        juce::NormalisableRange<float>(0.01f, 1.0f, 0.01f),
        defaultTimeRamp,
        juce::AudioParameterFloatAttributes().withLabel("s"));
    
    layout.add(std::move(baseTime),
              std::move(pitchOffset),
              std::move(scaleType),
              std::move(timeMode),
              std::move(feedback),
              std::move(wetDryMix),
              std::move(timeRamp));
    
    return layout;
}

HarmonicDelayProcessor::HarmonicDelayProcessor()
    : AudioProcessor(BusesProperties()
                    .withInput("Input", juce::AudioChannelSet::stereo(), true)
                    .withOutput("Output", juce::AudioChannelSet::stereo(), true))
    , apvts(*this, nullptr, "Parameters", createParameterLayout())
{
    // Initialize with nullptr buffer
    delayBufferSource.set(nullptr);
}

HarmonicDelayProcessor::~HarmonicDelayProcessor()
{
    delayBufferSource.cleanse();
}

const juce::String HarmonicDelayProcessor::getName() const
{
    return JucePlugin_Name;
}

bool HarmonicDelayProcessor::acceptsMidi() const
{
   #if JucePlugin_WantsMidiInput
    return true;
   #else
    return false;
   #endif
}

bool HarmonicDelayProcessor::producesMidi() const
{
   #if JucePlugin_ProducesMidiOutput
    return true;
   #else
    return false;
   #endif
}

bool HarmonicDelayProcessor::isMidiEffect() const
{
   #if JucePlugin_IsMidiEffect
    return true;
   #else
    return false;
   #endif
}

double HarmonicDelayProcessor::getTailLengthSeconds() const
{
    return 0.0;
}

int HarmonicDelayProcessor::getNumPrograms()
{
    return 1;   // NB: some hosts don't cope very well if you tell them there are 0 programs,
                // so this should be at least 1, even if you're not really implementing programs.
}

int HarmonicDelayProcessor::getCurrentProgram()
{
    return 0;
}

void HarmonicDelayProcessor::setCurrentProgram (int index)
{
    juce::ignoreUnused (index);
}

const juce::String HarmonicDelayProcessor::getProgramName (int index)
{
    juce::ignoreUnused (index);
    return {};
}

void HarmonicDelayProcessor::changeProgramName (int index, const juce::String& newName)
{
    juce::ignoreUnused (index, newName);
}

//==============================================================================
void HarmonicDelayProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    currentSampleRate = sampleRate;
    
    // Create processing spec for delay line
    juce::dsp::ProcessSpec spec;
    spec.sampleRate = sampleRate;
    spec.maximumBlockSize = samplesPerBlock;
    spec.numChannels = 2; // Stereo for now
    
    // Create and prepare new delay buffer
    auto newBuffer = std::make_unique<DelayBuffer>();
    newBuffer->prepare(spec, maxDelaySeconds);
    
    // Update the source and clean old buffers
    delayBufferSource.set(std::move(newBuffer));
    delayBufferSource.cleanse();
    
    // Initialize smoothed value
    smoothedDelayTime.reset(sampleRate, defaultTimeRamp);
    smoothedValuesForBlock.resize(samplesPerBlock);
}

void HarmonicDelayProcessor::releaseResources()
{
    // Set buffer to nullptr and clean up
    delayBufferSource.set(nullptr);
    delayBufferSource.cleanse();
}

bool HarmonicDelayProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
  #if JucePlugin_IsMidiEffect
    juce::ignoreUnused (layouts);
    return true;
  #else
    // This is the place where you check if the layout is supported.
    // In this template code we only support mono or stereo.
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::mono()
     && layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;

    // This checks if the input layout matches the output layout
   #if ! JucePlugin_IsSynth
    if (layouts.getMainOutputChannelSet() != layouts.getMainInputChannelSet())
        return false;
   #endif

    return true;
  #endif
}

void HarmonicDelayProcessor::processBlock (juce::AudioBuffer<float>& buffer,
                                              juce::MidiBuffer& midiMessages)
{
    juce::ignoreUnused (midiMessages);

    juce::ScopedNoDenormals noDenormals;
    auto totalNumInputChannels  = getTotalNumInputChannels();
    auto totalNumOutputChannels = getTotalNumOutputChannels();

    // In case we have more outputs than inputs, this code clears any output
    // channels that didn't contain input data, (because these aren't
    // guaranteed to be empty - they may contain garbage).
    // This is here to avoid people getting screaming feedback
    // when they first compile a plugin, but obviously you don't need to keep
    // this code if your algorithm always overwrites all the output channels.
    for (auto i = totalNumInputChannels; i < totalNumOutputChannels; ++i)
        buffer.clear (i, 0, buffer.getNumSamples());

    // This is the place where you'd normally do the guts of your plugin's
    // audio processing...
    // Make sure to reset the state if your inner loop is processing
    // the samples and the outer loop is handling the channels.
    // Alternatively, you can process the samples with the channels
    // interleaved by keeping the same state.
    for (int channel = 0; channel < totalNumInputChannels; ++channel)
    {
        auto* channelData = buffer.getWritePointer (channel);
        juce::ignoreUnused (channelData);
        // ..do something to the data...
    }
}

//==============================================================================
bool HarmonicDelayProcessor::hasEditor() const
{
    return true; // (change this to false if you choose to not supply an editor)
}

juce::AudioProcessorEditor* HarmonicDelayProcessor::createEditor()
{
    return new HarmonicDelayEditor (*this);
}

//==============================================================================
void HarmonicDelayProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    copyXmlToBinary(*xml, destData);
}

void HarmonicDelayProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xmlState(getXmlFromBinary(data, sizeInBytes));
    if (xmlState != nullptr)
        apvts.replaceState(juce::ValueTree::fromXml(*xmlState));
}

//==============================================================================
// This creates new instances of the plugin..
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new HarmonicDelayProcessor();
}
