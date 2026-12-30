// SPDX-FileCopyrightText: 2026 Trond Lossius
// SPDX-License-Identifier: AGPL-3.0-or-later

/** @file Help.cpp
    @brief The explanations of the controls. */

#include "tlos/Help.h"

namespace tlos
{
namespace
{
const juce::Identifier kHelpTitle { "helpTitle" };   ///< The property that names a control on its card.
constexpr int kPadding = 14;                         ///< Space inside the card.
constexpr int kTitleHeight = 20;                     ///< Height of the title line.

/** @return The explanation laid out to the card's width. */
juce::TextLayout layOut (const juce::String& text)
{
    juce::AttributedString string;
    string.append (text, uiFont (12.0f), colours::text);
    string.setWordWrap (juce::AttributedString::byWord);
    juce::TextLayout layout;
    layout.createLayout (string, (float) (HelpOverlay::kWidth - 2 * kPadding));
    return layout;
}

/** @return The name of a control: its help title, its title, or the text on it. */
juce::String nameOf (juce::Component& component)
{
    if (const auto set = component.getProperties()[kHelpTitle].toString(); set.isNotEmpty())
        return set;
    if (component.getTitle().isNotEmpty())
        return component.getTitle();
    if (const auto* button = dynamic_cast<const juce::Button*> (&component))
        return button->getButtonText();
    return {};
}
}

void setHelpTitle (juce::Component& component, const juce::String& title)
{
    component.getProperties().set (kHelpTitle, title);
}

Help findHelp (juce::Component& component, juce::Point<int> position, const juce::Component* root)
{
    for (auto* c = &component; c != nullptr && c != root; c = c->getParentComponent())
    {
        if (auto* provider = dynamic_cast<HelpProvider*> (c))
        {
            auto help = provider->helpAt (c->getLocalPoint (&component, position));
            if (help.text.isNotEmpty())
            {
                help.component = c;
                return help;
            }
        }

        if (auto* client = dynamic_cast<juce::TooltipClient*> (c))
            if (const auto text = client->getTooltip(); text.isNotEmpty())
                return { c, c->getLocalBounds(), nameOf (*c), text };
    }

    return {};
}

int HelpOverlay::cardHeight (const juce::String& text)
{
    return 2 * kPadding - 4 + kTitleHeight + juce::roundToInt (std::ceil (layOut (text).getHeight()));
}

void HelpOverlay::show (juce::Rectangle<int> control, juce::Rectangle<int> card, Arrow arrow, const juce::String& title, const juce::String& text)
{
    controlArea = control;
    cardArea = card;
    pointer = arrow;
    heading = title;
    body = text;
    repaint();
}

void HelpOverlay::clear()
{
    if (isShowingCard())
    {
        cardArea = controlArea = {};
        heading = body = {};
        repaint();
    }
}

void HelpOverlay::paint (juce::Graphics& g)
{
    if (! isShowingCard())
        return;

    g.setColour (colours::helpText);
    g.drawRoundedRectangle (controlArea.toFloat().expanded (2.0f), 7.0f, 1.5f);

    const auto card = cardArea.toFloat();
    juce::Path shape;
    shape.addRoundedRectangle (card, 9.0f);
    if (pointer == Arrow::Right)
    {
        const float y = juce::jlimit (card.getY() + 14.0f, card.getBottom() - 14.0f, (float) controlArea.getCentreY());
        shape.addTriangle (card.getRight() - 0.5f, y - 7.0f, card.getRight() + 8.0f, y, card.getRight() - 0.5f, y + 7.0f);
    }
    else if (pointer == Arrow::Top)
    {
        const float x = juce::jlimit (card.getX() + 14.0f, card.getRight() - 14.0f, (float) controlArea.getCentreX());
        shape.addTriangle (x - 7.0f, card.getY() + 0.5f, x, card.getY() - 7.0f, x + 7.0f, card.getY() + 0.5f);
    }
    g.setColour (colours::help.withAlpha (1.0f));
    g.fillPath (shape);
    g.setColour (colours::helpLine);
    g.drawRoundedRectangle (card.reduced (0.5f), 9.0f, 1.0f);

    auto area = cardArea.reduced (kPadding, kPadding - 4);
    g.setColour (colours::text);
    g.setFont (uiFont (13.0f, true));
    g.drawText (heading, area.removeFromTop (kTitleHeight), juce::Justification::centredLeft);
    layOut (body).draw (g, area.toFloat());
}

HelpBar::HelpBar()
{
    button.setTooltip ("Hints in this window: an explanation of what is under the mouse. Click again to switch them off.");
    button.onClick = [this] { if (onSwitch) onSwitch (! on); };
    addAndMakeVisible (button);
}

void HelpBar::setOn (bool shouldBeOn)
{
    if (on != shouldBeOn)
    {
        on = shouldBeOn;
        title = text = {};
        button.setLit (on);
        repaint();
    }
}

void HelpBar::show (const Help& help)
{
    const auto newTitle = on ? help.title : juce::String();
    const auto newText = on ? help.text : juce::String();
    if (newTitle != title || newText != text)
    {
        title = newTitle;
        text = newText;
        repaint();
    }
}

void HelpBar::resized()
{
    button.setBounds (4, getHeight() - 28, kSwitchWidth - 8, 24);
}

void HelpBar::paint (juce::Graphics& g)
{
    const auto box = on ? getLocalBounds() : getLocalBounds().removeFromBottom (32).removeFromLeft (kSwitchWidth);
    g.setColour (colours::help.withAlpha (1.0f));
    g.fillRoundedRectangle (box.toFloat(), 10.0f);
    g.setColour (colours::helpLine);
    g.drawRoundedRectangle (box.toFloat().reduced (0.5f), 10.0f, 1.0f);

    if (! on || text.isEmpty())
        return;

    juce::AttributedString string;
    if (title.isNotEmpty())
        string.append (title + "   ", uiFont (11.5f, true), colours::text);
    string.append (text, uiFont (11.5f), colours::text);
    string.setWordWrap (juce::AttributedString::byWord);
    string.setJustification (juce::Justification::centredLeft);
    string.draw (g, getLocalBounds().withTrimmedLeft (kSwitchWidth + 6).reduced (4, 3).toFloat());
}
}
