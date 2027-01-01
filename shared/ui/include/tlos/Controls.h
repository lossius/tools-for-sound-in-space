// SPDX-FileCopyrightText: 2026 Trond Lossius
// SPDX-License-Identifier: AGPL-3.0-or-later

/** @file Controls.h
    @brief The controls of the style guide that JUCE has no widget for: a segmented switch and a captioned dial. */

#pragma once

#include "tlos/LookAndFeel.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <functional>
#include <memory>
#include <vector>

namespace tlos
{
/** Two or three choices that are all visible, one of them chosen (Edit / View, x,y / Polar). The interface follows juce::ComboBox:
    choices have ids above 0. */
class SegmentedSwitch final : public juce::Component,
                              public juce::SettableTooltipClient
{
public:
    static constexpr int kHeight = 32;   ///< Height in pixels.

    /** Creates an empty switch. @param title  The name for screen readers. */
    explicit SegmentedSwitch (const juce::String& title = {});

    /** Adds a choice at the right. @param text  What it says. @param itemId  Its number, above 0. */
    void addItem (const juce::String& text, int itemId);

    /** Chooses an item. @param itemId  Its number. @param notification  Whether onChange is called (if the choice changes). */
    void setSelectedId (int itemId, juce::NotificationType notification = juce::sendNotificationSync);

    /** @return The number of the chosen item, 0 if none is. */
    int getSelectedId() const noexcept { return selectedId; }

    /** @return The number of choices. */
    int getNumItems() const noexcept { return (int) buttons.size(); }

    /** @return The text of a choice. @param index  Its place from the left, from 0. */
    juce::String getItemText (int index) const { return buttons[(size_t) index]->getButtonText(); }

    /** Called when the user (or setSelectedId() with a notification) changes the choice. */
    std::function<void()> onChange;

    /** Draws the inset the segments sit in. */
    void paint (juce::Graphics& g) override;

    /** Gives the segments equal widths. */
    void resized() override;

    /** Dims the switch while it is disabled. */
    void enablementChanged() override { setAlpha (isEnabled() ? 1.0f : 0.5f); }

private:
    std::vector<std::unique_ptr<juce::TextButton>> buttons;  ///< One per choice.
    std::vector<int> ids;                                    ///< Their numbers.
    int selectedId = 0;                                      ///< The chosen one.

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SegmentedSwitch)
};

/** A dial of the style guide: a rotary slider with its value below it and its name below the value. The slider belongs to the
    caller, which sets its range or attaches it to a parameter and keeps it alive as long as the dial. */
class Dial final : public juce::Component,
                   public juce::TooltipClient
{
public:
    static constexpr int kWidth = 76;    ///< Width in pixels.
    static constexpr int kHeight = 96;   ///< Height in pixels.

    /** Puts `slider` in a dial. @param slider  The slider; its style and text box are set here. @param name  The caption below. */
    Dial (juce::Slider& slider, const juce::String& name);

    /** @return The slider inside. */
    juce::Slider& getSlider() noexcept { return dialled; }

    /** Places the slider and the caption. */
    void resized() override;

    /** Lets the slider take the look of the window it is put in (it may have made its value box before). */
    void parentHierarchyChanged() override { dialled.sendLookAndFeelChange(); }

    /** @return The explanation of the slider, so that the caption explains it too. */
    juce::String getTooltip() override;

private:
    juce::Slider& dialled;  ///< The slider (not owned).
    juce::Label caption;    ///< The name.

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Dial)
};
}

namespace tlos
{
/** A number that is changed by dragging it up or down (like a number box in a DAW), or typed after a double-click. The field only says
    how far the mouse has moved; the owner turns that into a change of its value and writes it, so one field can change many things at once
    (the Selection card). Shift makes the steps ten times finer. */
class ScrubField final : public juce::Component,
                         public juce::SettableTooltipClient
{
public:
    static constexpr int kHeight = 46;   ///< Height in pixels.

    /** Creates a field. @param name  Its title, shown small above the value. */
    explicit ScrubField (const juce::String& name);

    /** Sets what the value says ("-2.40 m", or a dash for values that differ). @param text  The text. */
    void setValueText (const juce::String& text);

    /** @return The text of the value. */
    const juce::String& getValueText() const noexcept { return valueText; }

    /** @return The title. */
    const juce::String& getName() const noexcept { return title; }

    /** Called when a drag starts (open the change gestures here). */
    std::function<void()> onBegin;

    /** Called for every step of a drag. @param pixelsUp  How far up the mouse is from where it was pressed (negative = down), already scaled
        by 0.1 while Shift is held at the moment of each step, summed over the steps. */
    std::function<void (double pixelsUp)> onScrub;

    /** Called when the drag ends (close the change gestures here). */
    std::function<void()> onEnd;

    /** Called with the text the user typed after a double-click and confirmed with Return. */
    std::function<void (const juce::String&)> onTyped;

    /** If set, the field has a menu of named values: a small chevron is drawn and a click on it (or a right-click anywhere on the field) calls this instead of starting a drag. */
    std::function<void()> onMenu;

    /** Shows a word in place of the title ("Cardioid" instead of "Pattern" while the value is that named one; empty = the title). @param text  The word. */
    void setTitleSuffix (const juce::String& text);

    /** @return The word shown after the title. */
    const juce::String& getTitleSuffix() const noexcept { return titleSuffix; }

    /** Opens the text field for typing (as a double-click does), showing `text`. @param text  The text to start from. */
    void beginTyping (const juce::String& text);

    /** @return Whether the text field is open. */
    bool isTyping() const noexcept { return editor != nullptr; }

    /** Closes the text field without using what is in it. */
    void cancelTyping();

    /** Draws the field; a disabled one without the arrows and the chevron, its value muted. */
    void paint (juce::Graphics& g) override;

    /** Shows the state and gives back the normal mouse cursor while disabled. */
    void enablementChanged() override
    {
        setMouseCursor (isEnabled() ? juce::MouseCursor::UpDownResizeCursor : juce::MouseCursor::NormalCursor);
        repaint();
    }

    /** Places the text field. */
    void resized() override;

    /** Starts a drag. @param e  The mouse event. */
    void mouseDown (const juce::MouseEvent& e) override;
    /** Reports a step of the drag. @param e  The mouse event. */
    void mouseDrag (const juce::MouseEvent& e) override;
    /** Ends the drag. @param e  The mouse event. */
    void mouseUp (const juce::MouseEvent& e) override;
    /** Opens the text field. @param e  The mouse event. */
    void mouseDoubleClick (const juce::MouseEvent& e) override;
    /** Lights the field while the mouse is over it. @param e  The mouse event. */
    void mouseEnter (const juce::MouseEvent& e) override { juce::ignoreUnused (e); hot = true; repaint(); }
    /** Puts the light out. @param e  The mouse event. */
    void mouseExit (const juce::MouseEvent& e) override { juce::ignoreUnused (e); hot = false; repaint(); }

private:
    juce::String title;                         ///< The name above the value.
    juce::String valueText;                     ///< The value as text.
    juce::String titleSuffix;                   ///< A word shown in place of the title (the name of a preset).
    bool hot = false;                           ///< Whether the mouse is over it.
    bool dragging = false;                      ///< Whether a drag is going on.
    float lastY = 0.0f;                         ///< Mouse y at the previous step.
    double travelled = 0.0;                     ///< Pixels up since the press, scaled by the fine factor of each step.
    std::unique_ptr<juce::TextEditor> editor;   ///< The text field while typing.

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ScrubField)
};

/** A small button with one letter, M (mute) or S (solo), as in a DAW: quiet while off, red or amber while on. */
class LetterButton final : public juce::TextButton
{
public:
    static constexpr int kWidth = 26;    ///< Width in pixels.
    static constexpr int kHeight = 20;   ///< Height in pixels.

    /** Creates the button. @param letter  What it says. @param colourWhenOn  Its colour while switched on. */
    LetterButton (const juce::String& letter, juce::Colour colourWhenOn) : juce::TextButton (letter), onColour (colourWhenOn) {}

    /** Draws the letter on a small surface. */
    void paintButton (juce::Graphics& g, bool isMouseOver, bool isButtonDown) override;

private:
    juce::Colour onColour;  ///< The colour while on.
};

/** The author's name, linking to the site. Every plug-in's window has it in its lower left corner. */
class AuthorLink final : public juce::HyperlinkButton
{
public:
    static constexpr int kWidth = 84;    ///< Width in pixels.
    static constexpr int kHeight = 18;   ///< Height in pixels.

    /** Creates the link. */
    AuthorLink() : juce::HyperlinkButton ("Trond Lossius", juce::URL ("https://trondlossius.no"))
    {
        setFont (uiFont (11.0f), false, juce::Justification::centredLeft);
        setColour (juce::HyperlinkButton::textColourId, colours::muted);
    }
};

/** A header button that opens a menu: its text and a small drawn chevron. */
class MenuButton final : public juce::TextButton
{
public:
    /** Creates the button. @param text  What it says. */
    explicit MenuButton (const juce::String& text) : juce::TextButton (text) { getProperties().set ("flat", true); }

    /** Draws the text with the chevron after it. */
    void paintButton (juce::Graphics& g, bool isMouseOver, bool isButtonDown) override;
};

/** A button with a lamp before its text that shows whether something is switched on (OSC). */
class LampButton final : public juce::TextButton
{
public:
    /** Creates the button. @param text  What it says. */
    explicit LampButton (const juce::String& text) : juce::TextButton (text) { getProperties().set ("flat", true); }

    /** Lights the lamp or puts it out. @param shouldBeLit  Whether it is lit. */
    void setLit (bool shouldBeLit);

    /** @return Whether the lamp is lit. */
    bool isLit() const noexcept { return lit; }

    /** Draws the lamp and the text. */
    void paintButton (juce::Graphics& g, bool isMouseOver, bool isButtonDown) override;

private:
    bool lit = false;  ///< Whether the lamp is lit.
};

/** The menu of how many sources or speakers are in use. It offers only what fits the track, and writes its parameter inside a
    change gesture. The item ids are the counts. */
class CountMenu final : public juce::ComboBox
{
public:
    /** Creates an empty menu (sync() fills it). @param parameter  The count parameter; it must outlive the menu. */
    explicit CountMenu (juce::RangedAudioParameter& parameter);

    /** Offers 1 to `channels` and shows `effectiveValue`, without changing the parameter. A track of one channel or none disables
        the menu. @param effectiveValue  The count in use. @param channels  The channels of the track. */
    void sync (int effectiveValue, int channels);

    /** Called after the user chose a count. */
    std::function<void()> onCountChanged;

private:
    juce::RangedAudioParameter& target;  ///< The count parameter.
};
/** Keeps the Return key from pressing a button, or opening a menu, that was used earlier or never: a click on a button or
    menu under `root` does not give it the keyboard, and a component from which JUCE would hand the focus on to one (as it
    does when a typing box in it closes) takes the focus itself, though not on a click. Call it once the controls are there.
    @param root  The component to go through, itself included. */
void keepKeyboardFocusOff (juce::Component& root);

}
