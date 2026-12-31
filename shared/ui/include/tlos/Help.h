// SPDX-FileCopyrightText: 2026 Trond Lossius
// SPDX-License-Identifier: AGPL-3.0-or-later

/** @file Help.h
    @brief The explanations of the controls: where a control's text comes from, and the card that shows it beside the control. */

#pragma once

#include "tlos/Controls.h"
#include "tlos/LookAndFeel.h"

namespace tlos
{
/** The explanation of one control, or of one part of a component. */
struct Help
{
    juce::Component* component = nullptr;   ///< The control that is explained.
    juce::Rectangle<int> area;              ///< The part of it that is explained, in its own coordinates.
    juce::String title;                     ///< Its name.
    juce::String text;                      ///< What it does or means; empty if there is nothing to say.
};

/** A component with parts that are explained one by one (the Selection card's picture). */
class HelpProvider
{
public:
    /** Destroys the provider. */
    virtual ~HelpProvider() = default;

    /** @return The explanation of what is at `position` (its `component` is filled in by findHelp()); an empty text if nothing is.
        @param position  In the component's coordinates. */
    virtual Help helpAt (juce::Point<int> position) = 0;
};

/** Sets the name shown over a control's explanation, for a control whose own title or text does not name it.
    @param component  The control. @param title  The name. */
void setHelpTitle (juce::Component& component, const juce::String& title);

/** Finds what explains a place in the window. A control's explanation is its tooltip; the first of `component` and its parents
    (up to, not including, `root`) that has one, or is a HelpProvider with something to say there, wins.
    @param component  The component under the mouse.
    @param position   The mouse position in that component's coordinates.
    @param root       Where to stop. */
Help findHelp (juce::Component& component, juce::Point<int> position, const juce::Component* root);

/** The blue card that explains a control, and the outline round that control. It lies over the whole window and the mouse passes through it. */
class HelpOverlay final : public juce::Component
{
public:
    static constexpr int kWidth = 268;   ///< Width of the card in pixels.

    /** Which side of the card points at the control. */
    enum class Arrow { None, Right, Top };

    /** Creates the overlay, showing nothing. */
    HelpOverlay() { setInterceptsMouseClicks (false, false); }

    /** @return The height a card with this text needs, in pixels. @param text  The explanation. */
    static int cardHeight (const juce::String& text);

    /** Shows a card. @param control  The control's bounds. @param card  Where the card goes. @param arrow  Which side points at the control.
        @param title  The control's name. @param text  The explanation. All in the overlay's coordinates. */
    void show (juce::Rectangle<int> control, juce::Rectangle<int> card, Arrow arrow, const juce::String& title, const juce::String& text);

    /** Takes the card and the outline away. */
    void clear();

    /** @return Whether a card is shown. */
    bool isShowingCard() const noexcept { return ! cardArea.isEmpty(); }
    /** @return Where the card is (empty if none is shown). */
    juce::Rectangle<int> getCardArea() const noexcept { return cardArea; }
    /** @return The bounds of the control that is explained. */
    juce::Rectangle<int> getControlArea() const noexcept { return controlArea; }
    /** @return The name on the card. */
    const juce::String& getTitle() const noexcept { return heading; }
    /** @return The explanation on the card. */
    const juce::String& getText() const noexcept { return body; }

    /** Draws the outline and the card. */
    void paint (juce::Graphics& g) override;

private:
    juce::Rectangle<int> controlArea;   ///< The explained control.
    juce::Rectangle<int> cardArea;      ///< The card; empty when nothing is shown.
    Arrow pointer = Arrow::None;        ///< The side with the arrow.
    juce::String heading;               ///< The control's name.
    juce::String body;                  ///< The explanation.
};

/** The row along the bottom of the settings and table windows: the window's own Hints switch in the lower left corner and, while it is on, what
    the thing under the mouse is, in the same blue field. The height is fixed, so nothing moves when the switch is used. */
class HelpBar final : public juce::Component
{
public:
    static constexpr int kSwitchWidth = 80;   ///< Width of the field while it only holds the switch.

    /** Creates the bar, switched off. */
    HelpBar();

    /** Switches the explanations on or off. @param shouldBeOn  Whether they are on. */
    void setOn (bool shouldBeOn);
    /** @return Whether the explanations are on. */
    bool isOn() const noexcept { return on; }
    /** Shows an explanation (nothing while switched off). @param help  The explanation; an empty text empties the field. */
    void show (const Help& help);
    /** @return The name of what is explained (empty if nothing is). */
    const juce::String& getTitle() const noexcept { return title; }
    /** @return The explanation (empty if nothing is explained). */
    const juce::String& getText() const noexcept { return text; }
    /** @return The switch. */
    LampButton& getButton() noexcept { return button; }

    /** Called when the switch is clicked, with the state it asks for. */
    std::function<void (bool)> onSwitch;

    /** Places the switch in the lower left corner. */
    void resized() override;
    /** Draws the field and the explanation. */
    void paint (juce::Graphics& g) override;

private:
    LampButton button { "Hints" };   ///< Switches this window's explanations.
    bool on = false;                 ///< Whether they are on.
    juce::String title;              ///< The name of what is explained.
    juce::String text;               ///< Its explanation.
};
}
