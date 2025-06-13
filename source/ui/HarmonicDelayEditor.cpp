#include "HarmonicDelayEditor.h"

#include "../params/Params.h"
// Ensure juce_gui_basics is available for Font, Justification, Colours, either here or in HarmonicDelayEditor.h
// Assuming HarmonicDelayEditor.h correctly includes <juce_gui_basics/juce_gui_basics.h>

//==============================================================================
HarmonicDelayEditor::HarmonicDelayEditor(HarmonicDelayProcessor& p, PluginContext& pluginContext)
    : AudioProcessorEditor(&p), processorRef(p), pluginContext_(pluginContext)
{
    // Create the delay time component
    delayTimeControl = std::make_unique<DelayTimeComponent>(pluginContext_, Params::baseTimeID);
    addAndMakeVisible(delayTimeControl.get());

    // Create the pitch offset component
    pitchOffsetControl = std::make_unique<PitchOffsetComponent>(pluginContext_);
    addAndMakeVisible(pitchOffsetControl.get());

    // Create the pitch step sequencer
    pitchStepSequencerComponent = std::make_unique<PitchStepSequencerComponent>(pluginContext_);
    addAndMakeVisible(pitchStepSequencerComponent.get());
    
    // Create the internal clock component
    internalClockComponent = std::make_unique<InternalClockComponent>(processorRef);
    addAndMakeVisible(internalClockComponent.get());

    // Create and setup the feedback slider
    feedbackSlider = std::make_unique<juce::Slider>(juce::Slider::RotaryHorizontalVerticalDrag,
                                                   juce::Slider::TextBoxBelow);
    feedbackSlider->setTextBoxStyle(juce::Slider::TextBoxBelow, false, 80, 20);
    addAndMakeVisible(feedbackSlider.get());
    
    feedbackLabel = std::make_unique<juce::Label>("Feedback", "Feedback");
    feedbackLabel->setJustificationType(juce::Justification::centred);
    addAndMakeVisible(feedbackLabel.get());

    // Create and setup the mix slider
    mixSlider = std::make_unique<juce::Slider>(juce::Slider::RotaryHorizontalVerticalDrag,
                                              juce::Slider::TextBoxBelow);
    mixSlider->setTextBoxStyle(juce::Slider::TextBoxBelow, false, 80, 20);
    addAndMakeVisible(mixSlider.get());
    
    mixLabel = std::make_unique<juce::Label>("Mix", "Mix");
    mixLabel->setJustificationType(juce::Justification::centred);
    addAndMakeVisible(mixLabel.get());

    // Create and setup the time ramp slider
    timeRampSlider = std::make_unique<juce::Slider>(juce::Slider::RotaryHorizontalVerticalDrag,
                                                   juce::Slider::TextBoxBelow);
    timeRampSlider->setTextBoxStyle(juce::Slider::TextBoxBelow, false, 80, 20);
    addAndMakeVisible(timeRampSlider.get());
    
    timeRampLabel = std::make_unique<juce::Label>("Time Ramp", "Time Ramp");
    timeRampLabel->setJustificationType(juce::Justification::centred);
    addAndMakeVisible(timeRampLabel.get());

    // Create and setup the freeze button
    freezeButton = std::make_unique<juce::ToggleButton>("Freeze");
    addAndMakeVisible(freezeButton.get());
    
    freezeLabel = std::make_unique<juce::Label>("Freeze", "Freeze");
    freezeLabel->setJustificationType(juce::Justification::centred);
    addAndMakeVisible(freezeLabel.get());

    // Create and setup the scale type combo box
    scaleTypeBox = std::make_unique<juce::ComboBox>();
    scaleTypeBox->addItem("Chromatic", 1);
    scaleTypeBox->addItem("Major", 2);
    scaleTypeBox->addItem("Minor", 3);
    scaleTypeBox->addItem("Major Pentatonic", 4);
    scaleTypeBox->addItem("Minor Pentatonic", 5);
    addAndMakeVisible(scaleTypeBox.get());
    
    scaleTypeLabel = std::make_unique<juce::Label>("Scale Type", "Scale Type");
    scaleTypeLabel->setJustificationType(juce::Justification::centred);
    addAndMakeVisible(scaleTypeLabel.get());

    // Create and setup the time mode button
    timeModeButton = std::make_unique<juce::ToggleButton>("Time Mode (Seconds/Beats)");
    addAndMakeVisible(timeModeButton.get());

    // Create parameter attachments
    feedbackAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        pluginContext_.getAPVTS(), Params::feedbackID, *feedbackSlider);
    mixAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        pluginContext_.getAPVTS(), Params::wetDryMixID, *mixSlider);
    timeRampAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        pluginContext_.getAPVTS(), Params::timeRampID, *timeRampSlider);
    scaleTypeAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
        pluginContext_.getAPVTS(), Params::scaleTypeID, *scaleTypeBox);
    timeModeAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
        pluginContext_.getAPVTS(), Params::timeModeID, *timeModeButton);
    freezeAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
        pluginContext_.getAPVTS(), Params::freezeID, *freezeButton);

    // Setup the inspector button
    addAndMakeVisible(inspectButton);
    // inspectButton.onClick = [&] {
    //     if (!inspector)
    //     {
    //         inspector = std::make_unique<melatonin::Inspector>(*this);
    //         inspector->onClose = [this]() { inspector.reset(); };
    //     }
    //     inspector->setVisible(true);
    // };

    // Initialize the build date time label
    buildDateTimeLabel_ = std::make_unique<juce::Label>("BuildDateTimeLabel",
                                                         HarmonicDelayProcessor::getBuildDateTimeString());
    buildDateTimeLabel_->setFont(juce::Font(10.0f));
    buildDateTimeLabel_->setJustificationType(juce::Justification::topRight);
    buildDateTimeLabel_->setColour(juce::Label::textColourId, juce::Colours::grey);
    addAndMakeVisible(buildDateTimeLabel_.get());

    // Set the editor size
    setSize(700, 700);
}

HarmonicDelayEditor::~HarmonicDelayEditor()
{
}

void HarmonicDelayEditor::paint(juce::Graphics& g)
{
    // Fill the background
    g.fillAll(getLookAndFeel().findColour(juce::ResizableWindow::backgroundColourId));
}

void HarmonicDelayEditor::resized()
{
    auto bounds = getLocalBounds().reduced(20);
    
    // Top section for mode and scale
    auto topSection = bounds.removeFromTop(60);
    timeModeButton->setBounds(topSection.removeFromLeft(200));
    
    auto scaleArea = topSection.removeFromRight(200);
    scaleTypeLabel->setBounds(scaleArea.removeFromTop(20));
    scaleTypeBox->setBounds(scaleArea);

    // Middle section for delay time and pitch
    auto middleSection = bounds.removeFromTop(200);
    auto delayArea = middleSection.removeFromLeft(middleSection.getWidth() / 2);
    auto pitchArea = middleSection;

    delayTimeControl->setBounds(delayArea.reduced(10));
    pitchOffsetControl->setBounds(pitchArea.reduced(10));

    // Bottom section for feedback, mix, and ramp
    auto bottomSection = bounds.removeFromTop(100);
    auto sliderWidth = bottomSection.getWidth() / 3;

    auto feedbackArea = bottomSection.removeFromLeft(sliderWidth);
    feedbackLabel->setBounds(feedbackArea.removeFromTop(20));
    feedbackSlider->setBounds(feedbackArea.reduced(5));

    auto mixArea = bottomSection.removeFromLeft(sliderWidth);
    mixLabel->setBounds(mixArea.removeFromTop(20));
    mixSlider->setBounds(mixArea.reduced(5));

    auto rampArea = bottomSection;
    timeRampLabel->setBounds(rampArea.removeFromTop(20));
    timeRampSlider->setBounds(rampArea.reduced(5));

    // Add freeze button to the right of the ramp slider
    auto freezeArea = bottomSection.removeFromRight(80);
    freezeLabel->setBounds(freezeArea.removeFromTop(20));
    freezeButton->setBounds(freezeArea.reduced(5));

    // Sequencer section at the bottom
    auto sequencerSection = bounds.removeFromTop(150);
    pitchStepSequencerComponent->setBounds(sequencerSection);
    
    // Internal clock section (now smaller)
    auto internalClockSection = bounds.removeFromTop(80);
    internalClockComponent->setBounds(internalClockSection);

    // Place the inspect button at the bottom right
    // inspectButton.setBounds(getWidth() - 120, getHeight() - 40, 100, 30);

    // Position the build date time label in the top right corner of the editor window
    int labelHeight = 15;
    int labelWidth = 180; // Adjust width as needed for the string
    buildDateTimeLabel_->setBounds(getWidth() - labelWidth - 5, 5, labelWidth, labelHeight); // 5px padding from true top-right edge
}
