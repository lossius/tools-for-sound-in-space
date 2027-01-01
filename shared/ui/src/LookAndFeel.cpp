// SPDX-FileCopyrightText: 2026 Trond Lossius
// SPDX-License-Identifier: AGPL-3.0-or-later

/** @file LookAndFeel.cpp
    @brief The shared look. */

#include "tlos/LookAndFeel.h"

namespace tlos
{
juce::Font uiFont (float size, bool bold)
{
    return juce::Font (juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain));
}

LookAndFeel::LookAndFeel()
{
    setColour (juce::ResizableWindow::backgroundColourId, colours::background);
    setColour (juce::DocumentWindow::textColourId, colours::text);
    setColour (juce::Label::textColourId, colours::text);
    setColour (juce::Label::textWhenEditingColourId, colours::text);
    setColour (juce::Label::backgroundWhenEditingColourId, colours::knob);
    setColour (juce::Slider::textBoxTextColourId, colours::text);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxHighlightColourId, colours::selected);
    setColour (juce::Slider::rotarySliderFillColourId, colours::output);
    setColour (juce::Slider::backgroundColourId, colours::line);
    setColour (juce::Slider::trackColourId, colours::muted);
    setColour (juce::Slider::thumbColourId, colours::output);
    setColour (juce::TextEditor::backgroundColourId, colours::inset);
    setColour (juce::TextEditor::textColourId, colours::text);
    setColour (juce::TextEditor::outlineColourId, colours::line);
    setColour (juce::TextEditor::focusedOutlineColourId, colours::geometry);
    setColour (juce::TextEditor::highlightColourId, colours::selected);
    setColour (juce::CaretComponent::caretColourId, colours::text);
    setColour (juce::TextButton::buttonColourId, colours::inset);
    setColour (juce::TextButton::buttonOnColourId, colours::selected);
    setColour (juce::TextButton::textColourOffId, colours::text);
    setColour (juce::TextButton::textColourOnId, colours::text);
    setColour (juce::ToggleButton::textColourId, colours::text);
    setColour (juce::ToggleButton::tickColourId, colours::text);
    setColour (juce::ToggleButton::tickDisabledColourId, colours::geometry);
    setColour (juce::ComboBox::backgroundColourId, colours::inset);
    setColour (juce::ComboBox::textColourId, colours::text);
    setColour (juce::ComboBox::arrowColourId, colours::muted);
    setColour (juce::PopupMenu::backgroundColourId, colours::knob);
    setColour (juce::PopupMenu::textColourId, colours::text);
    setColour (juce::PopupMenu::headerTextColourId, colours::muted);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, colours::selected);
    setColour (juce::PopupMenu::highlightedTextColourId, colours::text);
    setColour (juce::ListBox::backgroundColourId, colours::panel);
    setColour (juce::ListBox::outlineColourId, juce::Colours::transparentBlack);
    setColour (juce::TableHeaderComponent::backgroundColourId, colours::panel);
    setColour (juce::TableHeaderComponent::textColourId, colours::muted);
    setColour (juce::TableHeaderComponent::outlineColourId, colours::line);
    setColour (juce::ScrollBar::thumbColourId, colours::geometry);
    setColour (juce::TooltipWindow::backgroundColourId, colours::knob);
    setColour (juce::TooltipWindow::textColourId, colours::text);
    setColour (juce::TooltipWindow::outlineColourId, colours::geometry);
}

void LookAndFeel::drawLinearSlider (juce::Graphics& g, int x, int y, int width, int height, float position, float minPosition, float maxPosition,
                                    juce::Slider::SliderStyle style, juce::Slider& slider)
{
    // A slider that does nothing just now is faded as a whole, not only its number.
    const bool faded = ! slider.isEnabled();
    if (faded)
        g.beginTransparencyLayer (0.3f);

    juce::LookAndFeel_V4::drawLinearSlider (g, x, y, width, height, position, minPosition, maxPosition, style, slider);

    if (const auto* value = slider.getProperties().getVarPointer ("defaultValue"))
    {
        // A hair across the slider at its default.
        const float at = std::floor (slider.getPositionOfValue ((double) *value));
        const float half = style == juce::Slider::LinearBar ? 0.5f * (float) height - 1.0f : 10.0f;
        g.setColour (colours::text.withAlpha (0.7f));
        g.fillRect (juce::Rectangle<float> (at, (float) y + 0.5f * (float) height - half, 1.0f, 2.0f * half));
    }

    if (faded)
        g.endTransparencyLayer();
}

void LookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height, float position,
                                    float, float, juce::Slider& slider)
{
    const auto area = juce::Rectangle<int> (x, y, width, height).toFloat();
    const float size = juce::jmin (area.getWidth(), area.getHeight(), 60.0f);
    const auto centre = area.getCentre();
    const float radius = size * 0.5f - 3.0f;
    const float face = radius - 7.0f;
    const bool enabled = slider.isEnabled();
    constexpr float sweep = juce::MathConstants<float>::pi * 0.75f;

    // Angles run clockwise from the top. A range that reaches below zero fills from zero.
    const float angle = -sweep + 2.0f * sweep * position;
    const float from = slider.getMinimum() < 0.0 ? -sweep + 2.0f * sweep * static_cast<float> (slider.valueToProportionOfLength (0.0)) : -sweep;

    g.setColour (colours::knob);
    g.fillEllipse (juce::Rectangle<float> (face * 2.0f, face * 2.0f).withCentre (centre));

    const juce::PathStrokeType stroke (4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
    juce::Path track;
    track.addCentredArc (centre.x, centre.y, radius, radius, 0.0f, -sweep, sweep, true);
    g.setColour (colours::line);
    g.strokePath (track, stroke);

    if (enabled && std::abs (angle - from) > 0.02f)
    {
        juce::Path arc;
        arc.addCentredArc (centre.x, centre.y, radius, radius, 0.0f, juce::jmin (from, angle), juce::jmax (from, angle), true);
        g.setColour (slider.findColour (juce::Slider::rotarySliderFillColourId));
        g.strokePath (arc, stroke);
    }

    g.setColour (enabled ? colours::text : colours::muted);
    g.drawLine ({ centre.getPointOnCircumference (face * 0.33f, angle), centre.getPointOnCircumference (face * 0.9f, angle) }, 2.5f);
}

void LookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& button, const juce::Colour& colour,
                                        bool highlighted, bool down)
{
    const auto area = button.getLocalBounds().toFloat();
    const bool segment = button.getProperties()["segment"];

    if (segment || button.getProperties()["flat"])
    {
        const bool chosen = (segment || button.getProperties()["latched"]) && button.getToggleState();   // a latched flat button stays lit while on
        if (chosen || down)
            g.setColour (colours::selected);
        else if (highlighted && button.isEnabled())
            g.setColour (colours::line);
        else
            return;

        g.fillRoundedRectangle (area, 6.0f);
        return;
    }

    g.setColour (down ? colours::selected : highlighted && button.isEnabled() ? colours::line : colour);
    g.fillRoundedRectangle (area, 8.0f);
}

void LookAndFeel::drawTableHeaderBackground (juce::Graphics& g, juce::TableHeaderComponent& header)
{
    auto area = header.getLocalBounds();
    g.setColour (header.findColour (juce::TableHeaderComponent::outlineColourId));
    g.fillRect (area.removeFromBottom (1));
    g.setColour (header.findColour (juce::TableHeaderComponent::backgroundColourId));
    g.fillRect (area);

    // Lines only between the groups of columns, not between all columns.
    g.setColour (header.findColour (juce::TableHeaderComponent::outlineColourId));
    for (int i = 0; i < header.getNumColumns (true); ++i)
        if (header.getProperties()["groupLine" + juce::String (header.getColumnIdOfIndex (i, true))])
            g.fillRect (header.getColumnPosition (i).getX() - 1, 0, 1, area.getHeight());
}

void LookAndFeel::drawTableHeaderColumn (juce::Graphics& g, juce::TableHeaderComponent& header, const juce::String& columnName, int columnId,
                                         int width, int height, bool, bool, int)
{
    bool centred = false;
    if (const auto* list = header.getProperties() ["centredColumns"].getArray())
        for (const auto& id : *list)
            centred = centred || (int) id == columnId;

    g.setColour (header.findColour (juce::TableHeaderComponent::textColourId));
    g.setFont (uiFont (12.0f));
    const int inset = header.getProperties().getWithDefault ("inset" + juce::String (columnId), 8);
    g.drawFittedText (columnName, centred ? juce::Rectangle<int> (0, 0, width, height) : juce::Rectangle<int> (8, 0, width - 8 - inset, height),
                      centred ? juce::Justification::centred : juce::Justification::centredRight, 1, 0.9f);
}

juce::Font LookAndFeel::getTextButtonFont (juce::TextButton&, int)
{
    return uiFont (13.0f);
}

juce::Label* LookAndFeel::createSliderTextBox (juce::Slider& slider)
{
    auto* label = LookAndFeel_V4::createSliderTextBox (slider);
    label->setFont (uiFont (13.0f));
    return label;
}

void LookAndFeel::drawComboBox (juce::Graphics& g, int width, int height, bool, int, int, int, int, juce::ComboBox& box)
{
    g.setColour (box.findColour (juce::ComboBox::backgroundColourId));
    g.fillRoundedRectangle (juce::Rectangle<int> (width, height).toFloat(), 8.0f);

    const float x = static_cast<float> (width) - 16.0f;
    const float y = static_cast<float> (height) * 0.5f;
    juce::Path arrow;
    arrow.startNewSubPath (x - 4.0f, y - 2.0f);
    arrow.lineTo (x, y + 2.0f);
    arrow.lineTo (x + 4.0f, y - 2.0f);
    g.setColour (box.findColour (juce::ComboBox::arrowColourId).withMultipliedAlpha (box.isEnabled() ? 1.0f : 0.4f));
    g.strokePath (arrow, juce::PathStrokeType (1.5f));
}

void LookAndFeel::positionComboBoxText (juce::ComboBox& box, juce::Label& label)
{
    label.setBounds (6, 1, box.getWidth() - 32, box.getHeight() - 2);
    label.setFont (getComboBoxFont (box));
}

juce::Font LookAndFeel::getComboBoxFont (juce::ComboBox&)
{
    return uiFont (13.0f);
}

juce::Font LookAndFeel::getPopupMenuFont()
{
    return uiFont (13.0f);
}
}
