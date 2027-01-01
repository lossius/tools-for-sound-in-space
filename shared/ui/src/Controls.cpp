// SPDX-FileCopyrightText: 2026 Trond Lossius
// SPDX-License-Identifier: AGPL-3.0-or-later

/** @file Controls.cpp
    @brief The segmented switch and the dial. */

#include "tlos/Controls.h"

namespace tlos
{
namespace
{
/** @return Whether the component is something the Return key would act on. @param c  The component, or nullptr. */
bool isPressable (const juce::Component* c) noexcept
{
    return dynamic_cast<const juce::Button*> (c) != nullptr || dynamic_cast<const juce::ComboBox*> (c) != nullptr;
}

/** @return Whether there is a button or menu anywhere under the component. @param c  The component. */
bool holdsPressable (const juce::Component& c) noexcept
{
    for (auto* child : c.getChildren())
        if (isPressable (child) || holdsPressable (*child))
            return true;
    return false;
}

/** Stops clicks on a component and everything in it from moving the keyboard focus. @param c  The component. */
void ignoreClickFocus (juce::Component& c)
{
    c.setMouseClickGrabsKeyboardFocus (false);
    for (auto* child : c.getChildren())
        ignoreClickFocus (*child);
}
}

void keepKeyboardFocusOff (juce::Component& root)
{
    if (isPressable (&root))
    {
        ignoreClickFocus (root);
        return;
    }

    for (auto* child : root.getChildren())
        keepKeyboardFocusOff (*child);

    // Hidden controls count too: they may be shown later.
    if (! root.getWantsKeyboardFocus() && holdsPressable (root))
    {
        root.setWantsKeyboardFocus (true);
        root.setMouseClickGrabsKeyboardFocus (false);
    }
}

SegmentedSwitch::SegmentedSwitch (const juce::String& title)
{
    setTitle (title);
}

void SegmentedSwitch::addItem (const juce::String& text, int itemId)
{
    auto button = std::make_unique<juce::TextButton> (text);
    button->getProperties().set ("segment", true);
    button->onClick = [this, itemId] { setSelectedId (itemId); };
    addAndMakeVisible (*button);
    buttons.push_back (std::move (button));
    ids.push_back (itemId);
    resized();
}

void SegmentedSwitch::setSelectedId (int itemId, juce::NotificationType notification)
{
    const bool changed = itemId != selectedId;
    selectedId = itemId;

    for (size_t i = 0; i < buttons.size(); ++i)
        buttons[i]->setToggleState (ids[i] == itemId, juce::dontSendNotification);

    if (changed && notification != juce::dontSendNotification && onChange)
        onChange();
}

void SegmentedSwitch::paint (juce::Graphics& g)
{
    g.setColour (colours::inset);
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 8.0f);
}

void SegmentedSwitch::resized()
{
    if (buttons.empty())
        return;

    auto area = getLocalBounds().reduced (2);
    const int width = area.getWidth() / (int) buttons.size();
    for (auto& button : buttons)
    {
        button->setTooltip (getTooltip());
        button->setBounds (&button == &buttons.back() ? area : area.removeFromLeft (width));
    }
}

//==============================================================================
juce::String Dial::getTooltip()
{
    for (auto* child : getChildren())
        if (auto* slider = dynamic_cast<juce::Slider*> (child))
            return slider->getTooltip();

    return {};
}

Dial::Dial (juce::Slider& slider, const juce::String& name) : dialled (slider)
{
    dialled.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    // The arc as it is drawn: 135 degrees to each side of the top.
    dialled.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
    dialled.setTextBoxStyle (juce::Slider::TextBoxBelow, false, kWidth, 18);
    dialled.setTitle (name);

    caption.setText (name, juce::dontSendNotification);
    caption.setFont (uiFont (11.0f));
    caption.setColour (juce::Label::textColourId, colours::muted);
    caption.setJustificationType (juce::Justification::centred);
    caption.setBorderSize ({});
    caption.setInterceptsMouseClicks (false, false);

    addAndMakeVisible (dialled);
    addAndMakeVisible (caption);
    setSize (kWidth, kHeight);
}

void Dial::resized()
{
    dialled.setBounds (0, 0, getWidth(), getHeight() - 16);
    caption.setBounds (0, getHeight() - 15, getWidth(), 14);
}
}

namespace tlos
{
ScrubField::ScrubField (const juce::String& name) : title (name)
{
    setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
    setWantsKeyboardFocus (false);
}

void ScrubField::setValueText (const juce::String& text)
{
    if (text != valueText)
    {
        valueText = text;
        repaint();
    }
}

void ScrubField::setTitleSuffix (const juce::String& text)
{
    if (text != titleSuffix)
    {
        titleSuffix = text;
        repaint();
    }
}

void ScrubField::beginTyping (const juce::String& text)
{
    if (editor != nullptr)
        return;

    editor = std::make_unique<juce::TextEditor>();
    editor->setFont (uiFont (14.0f));
    editor->setJustification (juce::Justification::centredLeft);
    editor->setIndents (0, 0);
    editor->setBorder ({});
    editor->setColour (juce::TextEditor::backgroundColourId, colours::knob);
    editor->setColour (juce::TextEditor::textColourId, colours::text);
    editor->setColour (juce::TextEditor::outlineColourId, juce::Colours::transparentBlack);
    editor->setColour (juce::TextEditor::focusedOutlineColourId, juce::Colours::transparentBlack);
    editor->setColour (juce::TextEditor::highlightColourId, colours::selected);
    editor->setText (text, false);
    addAndMakeVisible (*editor);
    resized();

    juce::Component::SafePointer<ScrubField> safe (this);
    editor->onReturnKey = [safe]
    {
        juce::MessageManager::callAsync ([safe]
        {
            if (safe == nullptr || safe->editor == nullptr)
                return;

            const auto typed = safe->editor->getText();
            safe->cancelTyping();
            if (safe->onTyped)
                safe->onTyped (typed);
        });
    };
    editor->onEscapeKey = [safe] { juce::MessageManager::callAsync ([safe] { if (safe != nullptr) safe->cancelTyping(); }); };
    editor->onFocusLost = [safe] { juce::MessageManager::callAsync ([safe] { if (safe != nullptr) safe->cancelTyping(); }); };
    editor->grabKeyboardFocus();
    editor->selectAll();
    repaint();
}

void ScrubField::cancelTyping()
{
    if (editor != nullptr)
    {
        editor.reset();
        repaint();
    }
}

void ScrubField::paint (juce::Graphics& g)
{
    auto area = getLocalBounds().toFloat();
    // The grey area is drawn by the owner (several fields share one); a field only lights up under the mouse.
    if (dragging || (hot && isEnabled()))
    {
        g.setColour (dragging ? colours::selected : colours::knob);
        g.fillRoundedRectangle (area, 7.0f);
    }

    const bool narrow = getWidth() < 90;
    area = area.withTrimmedLeft (narrow ? 7.0f : 9.0f).withTrimmedRight (narrow ? 4.0f : 9.0f).withTrimmedTop (5.0f).withTrimmedBottom (5.0f);
    g.setColour (colours::muted);
    g.setFont (uiFont (11.0f));
    g.drawFittedText (titleSuffix.isEmpty() ? title : titleSuffix, area.removeFromTop (14.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.75f);

    // A disabled field only shows its value: no chevron, no arrows.
    if (! isEnabled())
    {
        g.setColour (colours::muted);
        g.setFont (uiFont (14.0f));
        g.drawText (valueText, area, juce::Justification::centredLeft);
        return;
    }

    // The chevron of the menu of named values is at the far right, in a place of its own; the arrows are left of it.
    const auto chevron = onMenu ? area.removeFromRight (narrow ? 13.0f : 18.0f).withSizeKeepingCentre (9.0f, 9.0f) : juce::Rectangle<float>();

    // Two small arrows say that the number can be dragged up and down.
    const auto arrows = area.removeFromRight (10.0f).withSizeKeepingCentre (8.0f, 16.0f);
    juce::Path up, down;
    up.addTriangle (arrows.getCentreX(), arrows.getY(), arrows.getRight(), arrows.getY() + 6.0f, arrows.getX(), arrows.getY() + 6.0f);
    down.addTriangle (arrows.getCentreX(), arrows.getBottom(), arrows.getRight(), arrows.getBottom() - 6.0f, arrows.getX(), arrows.getBottom() - 6.0f);
    g.setColour (hot || dragging ? colours::muted : colours::speakerRim);
    g.fillPath (up);
    g.fillPath (down);

    if (onMenu)
    {
        juce::Path v;
        v.startNewSubPath (chevron.getX(), chevron.getY() + 2.0f);
        v.lineTo (chevron.getCentreX(), chevron.getBottom() - 2.0f);
        v.lineTo (chevron.getRight(), chevron.getY() + 2.0f);
        g.setColour (hot ? colours::text : colours::muted);
        g.strokePath (v, juce::PathStrokeType (1.5f));
    }

    if (editor == nullptr)
    {
        g.setColour (valueText == juce::String (juce::CharPointer_UTF8 ("\xe2\x80\x93")) ? colours::muted : colours::text);
        g.setFont (uiFont (14.0f));
        g.drawText (valueText, area, juce::Justification::centredLeft);
    }
}

void ScrubField::resized()
{
    if (editor != nullptr)
        editor->setBounds (getLocalBounds().reduced (9, 5).withTrimmedTop (14).withTrimmedRight (10));
}

void ScrubField::mouseDown (const juce::MouseEvent& e)
{
    if (editor != nullptr || ! isEnabled())
        return;

    if (onMenu && (e.mods.isPopupMenu() || e.position.x > (float) getWidth() - (getWidth() < 90 ? 18.0f : 31.0f)))   // a right-click, or a click on the chevron (the arrows keep dragging)
    {
        onMenu();
        return;
    }
    if (e.mods.isPopupMenu())
        return;

    dragging = true;
    lastY = e.position.y;
    travelled = 0.0;
    if (onBegin)
        onBegin();
    repaint();
}

void ScrubField::mouseDrag (const juce::MouseEvent& e)
{
    if (! dragging)
        return;

    travelled += (double) (lastY - e.position.y) * (e.mods.isShiftDown() ? 0.1 : 1.0);
    lastY = e.position.y;
    if (onScrub)
        onScrub (travelled);
}

void ScrubField::mouseUp (const juce::MouseEvent&)
{
    if (! dragging)
        return;

    dragging = false;
    if (onEnd)
        onEnd();
    repaint();
}

void ScrubField::mouseDoubleClick (const juce::MouseEvent&)
{
    if (onTyped && isEnabled())
        beginTyping (valueText == juce::String (juce::CharPointer_UTF8 ("\xe2\x80\x93")) ? juce::String() : valueText.upToFirstOccurrenceOf (" ", false, false));
}

void LetterButton::paintButton (juce::Graphics& g, bool isMouseOver, bool isButtonDown)
{
    const auto area = getLocalBounds().toFloat();
    const bool on = getToggleState();
    const float alpha = isEnabled() ? 1.0f : 0.45f;
    g.setColour ((on ? onColour : isButtonDown ? colours::selected : isMouseOver && isEnabled() ? colours::line : colours::knob).withMultipliedAlpha (alpha));
    g.fillRoundedRectangle (area, 5.0f);
    g.setColour ((on ? colours::background : colours::muted).withMultipliedAlpha (alpha));
    g.setFont (uiFont (11.0f, true));
    g.drawText (getButtonText(), area, juce::Justification::centred);
}

void MenuButton::paintButton (juce::Graphics& g, bool isMouseOver, bool isButtonDown)
{
    getLookAndFeel().drawButtonBackground (g, *this, findColour (buttonColourId), isMouseOver, isButtonDown);

    auto area = getLocalBounds().reduced (10, 0);
    const auto arrow = area.removeFromRight (8).toFloat().getCentre();
    g.setColour (colours::text);
    g.setFont (uiFont (13.0f));
    g.drawText (getButtonText(), area, juce::Justification::centredLeft);

    juce::Path chevron;
    chevron.startNewSubPath (arrow.translated (-4.0f, -2.0f));
    chevron.lineTo (arrow.translated (0.0f, 2.0f));
    chevron.lineTo (arrow.translated (4.0f, -2.0f));
    g.setColour (colours::muted);
    g.strokePath (chevron, juce::PathStrokeType (1.5f));
}

void LampButton::setLit (bool shouldBeLit)
{
    if (lit != shouldBeLit)
    {
        lit = shouldBeLit;
        repaint();
    }
}

void LampButton::paintButton (juce::Graphics& g, bool isMouseOver, bool isButtonDown)
{
    getLookAndFeel().drawButtonBackground (g, *this, findColour (buttonColourId), isMouseOver, isButtonDown);

    auto area = getLocalBounds().reduced (10, 0);
    const auto lamp = area.removeFromLeft (8).toFloat().withSizeKeepingCentre (8.0f, 8.0f);
    area.removeFromLeft (6);

    if (lit)
    {
        g.setColour (colours::output);
        g.fillEllipse (lamp);
    }
    else
    {
        g.setColour (colours::muted);
        g.drawEllipse (lamp.reduced (0.5f), 1.0f);
    }

    g.setColour (colours::text);
    g.setFont (uiFont (13.0f));
    g.drawText (getButtonText(), area, juce::Justification::centredLeft);
}

CountMenu::CountMenu (juce::RangedAudioParameter& parameter) : target (parameter)
{
    onChange = [this]
    {
        if (getSelectedId() <= 0)
            return;

        target.beginChangeGesture();
        target.setValueNotifyingHost (target.convertTo0to1 ((float) getSelectedId()));
        target.endChangeGesture();

        if (onCountChanged)
            onCountChanged();
    };
}

void CountMenu::sync (int effectiveValue, int channels)
{
    const int count = std::max (channels, 1);
    setEnabled (channels > 1);

    if (getNumItems() != count)
    {
        clear (juce::dontSendNotification);
        for (int i = 1; i <= count; ++i)
            addItem (juce::String (i), i);
    }

    if (getSelectedId() != effectiveValue)
        setSelectedId (effectiveValue, juce::dontSendNotification);
}
}
