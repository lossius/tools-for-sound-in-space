// SPDX-FileCopyrightText: 2026 Trond Lossius
// SPDX-License-Identifier: AGPL-3.0-or-later

/** @file LookAndFeel.h
    @brief The colours, type and drawing every plugin of the family shares (docs/design/GUI.md). */

#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace tlos
{
/** The colours of the style guide. Bright colour means a source; everything else is neutral. */
namespace colours
{
    inline const juce::Colour background { 0xff0c0c0d };  ///< The window.
    inline const juce::Colour panel      { 0xff151517 };  ///< Cards and the pad.
    inline const juce::Colour inset      { 0xff1d1d20 };  ///< Menus, segmented switches, header groups.
    inline const juce::Colour knob       { 0xff242428 };  ///< Dials, pop-up menus, unused speakers.
    inline const juce::Colour selected   { 0xff38383e };  ///< Chosen segment, selected table row.
    inline const juce::Colour line       { 0xff2a2a2e };  ///< Knob tracks, dividers.
    inline const juce::Colour grid       { 0xff222226 };  ///< Pad grid and rings.
    inline const juce::Colour geometry   { 0xff3a3a41 };  ///< Triangulation, speaker pairs, menu borders.
    inline const juce::Colour text       { 0xffececee };  ///< Values and titles.
    inline const juce::Colour pattern    { 0xff6f9a94 };  ///< Pickup patterns of microphones: a muted teal, apart from the speaker squares that can be dragged.
    inline const juce::Colour muted      { 0xffa2a2aa };  ///< Control names, grid labels, secondary text.
    inline const juce::Colour output     { 0xffd6d6dc };  ///< Badges, dial arcs of global settings.
    inline const juce::Colour speakerFed { 0xff404047 };  ///< A speaker a source feeds.
    inline const juce::Colour speakerRim { 0xff55555d };  ///< The rim of every speaker.
    inline const juce::Colour muteOn     { 0xffe0564f };  ///< The M button while muted.
    inline const juce::Colour soloOn     { 0xffe2b23c };  ///< The S button while soloed.
    inline const juce::Colour testOn     { 0xffb392f0 };  ///< The T button, the ring and the table row while the test signal is on a channel.
    inline const juce::Colour help       { 0xf2182030 };  ///< The hints overlay: a blue-grey tint, so it reads as help and not as a control.
    inline const juce::Colour helpLine   { 0xff2f3a52 };  ///< Its border, and the border of the Selection card.
    inline const juce::Colour helpText   { 0xff8aa0c8 };  ///< Its muted text.
}

/** @return A font in the family's type at `size` pixels. @param size  The height in pixels. @param bold  Whether it is the bold face. */
juce::Font uiFont (float size, bool bold = false);

/** Draws dials, segmented switches, menus and buttons in the style of the family. Plugins set no colours of their own. */
class LookAndFeel : public juce::LookAndFeel_V4
{
public:
    /** Sets the colours. */
    LookAndFeel();

    /** A flat disc, one pointer and a 4 px arc from -135 to +135 degrees. */
    void drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height, float position,
                           float startAngle, float endAngle, juce::Slider& slider) override;

    /** A slider with the property "defaultValue" (in its own units) gets a small mark where that value is. */
    void drawLinearSlider (juce::Graphics& g, int x, int y, int width, int height, float position, float minPosition, float maxPosition,
                           juce::Slider::SliderStyle style, juce::Slider& slider) override;

    /** A button is a quiet rounded surface; one with the property "segment" is part of a switch and filled when chosen, one with the
        property "flat" sits on a surface that draws itself and only shows where the mouse is. */
    void drawButtonBackground (juce::Graphics& g, juce::Button& button, const juce::Colour& colour,
                               bool highlighted, bool down) override;

    /** @return The type of buttons. */
    juce::Font getTextButtonFont (juce::TextButton& button, int height) override;

    /** The header of a table, with lines only before the columns whose property "groupLine<id>" is set. */
    void drawTableHeaderBackground (juce::Graphics& g, juce::TableHeaderComponent& header) override;

    /** A column title in a table header: aligned to the right like the numbers under it (8 px in, as the cells), or centred over a column whose
        ID is in the header's property "centredColumns" (the check boxes). */
    void drawTableHeaderColumn (juce::Graphics& g, juce::TableHeaderComponent& header, const juce::String& columnName, int columnId,
                                int width, int height, bool isMouseOver, bool isMouseDown, int columnFlags) override;

    /** @return The box under a dial, in 13 px type. */
    juce::Label* createSliderTextBox (juce::Slider& slider) override;

    /** A menu is a rounded surface without an outline. */
    void drawComboBox (juce::Graphics& g, int width, int height, bool down, int buttonX, int buttonY,
                       int buttonW, int buttonH, juce::ComboBox& box) override;

    /** Sets the chosen text well inside the menu. */
    void positionComboBoxText (juce::ComboBox& box, juce::Label& label) override;

    /** @return The type of menus. */
    juce::Font getComboBoxFont (juce::ComboBox& box) override;

    /** @return The type of menu items. */
    juce::Font getPopupMenuFont() override;
};

/** Puts the shared look on a component for as long as it lives. Declare it as the first member of a window or editor: the look is
    taken off again before it can be destroyed. */
class ScopedLook final
{
public:
    /** Applies the look. @param target  The component; it must outlive this object. */
    explicit ScopedLook (juce::Component& target) : component (target) { component.setLookAndFeel (&look.get()); }

    /** Takes the look off. */
    ~ScopedLook() { component.setLookAndFeel (nullptr); }

private:
    juce::SharedResourcePointer<LookAndFeel> look;  ///< One look for all open windows.
    juce::Component& component;                     ///< Where it is applied.

    JUCE_DECLARE_NON_COPYABLE (ScopedLook)
};
}
