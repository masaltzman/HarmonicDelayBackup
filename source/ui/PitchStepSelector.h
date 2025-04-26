#pragma once
#include <juce_core/juce_core.h>
#include <juce_gui_basics/juce_gui_basics.h>

class PitchStepSelector : public juce::Component
{
public:
    PitchStepSelector (juce::StringArray choices, std::function<void (int)> onChoice)
        : items (choices), onSelect (onChoice)
    {
        label.setText ("0", juce::dontSendNotification);
        label.setJustificationType (juce::Justification::centred);
        label.setInterceptsMouseClicks (false, false);
        addAndMakeVisible (label);
    }

    void mouseDown (const juce::MouseEvent&) override
    {
        juce::PopupMenu menu;
        for (int i = 0; i < items.size(); ++i)
            menu.addItem (i + 1, items[i]);

        menu.showMenuAsync (juce::PopupMenu::Options(),
            [this] (int result) {
                if (result > 0)
                {
                    label.setText (items[result - 1], juce::dontSendNotification);
                    if (onSelect)
                        onSelect (result - 1);
                }
            });
    }

    void setSelectedItemIndex(int index)
    {
        if (index >= 0 && index < items.size())
        {
            label.setText(items[index], juce::dontSendNotification);
        }
    }

    void resized() override
    {
        label.setBounds (getLocalBounds());
    }

private:
    juce::Label label;
    juce::StringArray items;
    std::function<void (int)> onSelect;
};
