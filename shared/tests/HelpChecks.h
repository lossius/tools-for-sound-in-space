// SPDX-FileCopyrightText: 2026 Trond Lossius
// SPDX-License-Identifier: AGPL-3.0-or-later

/** @file HelpChecks.h
    @brief A check of the editor tests: every control has an explanation. */

#pragma once

#include "tlos/Controls.h"
#include "tlos/Help.h"

namespace tlos::test
{
/** Names what could let the Return key press a button or open a menu that the user did not choose: a button or menu that
    takes keyboard focus when clicked, and a component from which JUCE would hand the focus on to one (as it does when a
    typing box in it closes).
    @param component  Where to start. @param found  Receives the names. */
inline void findFocusTakers (juce::Component& component, juce::StringArray& found)
{
    const auto isControl = [] (const juce::Component* c)
    {
        return dynamic_cast<const juce::Button*> (c) != nullptr || dynamic_cast<const juce::ComboBox*> (c) != nullptr;
    };
    const auto name = [] (const juce::Component& c)
    {
        auto* button = dynamic_cast<const juce::Button*> (&c);
        return (button != nullptr ? button->getButtonText() : c.getTitle()) + " (" + typeid (c).name() + ")";
    };

    if (isControl (&component))
    {
        if (component.getMouseClickGrabsKeyboardFocus())
            found.addIfNotAlreadyThere ("a click focuses " + name (component));
    }
    else if (! component.getWantsKeyboardFocus())
    {
        if (auto traverser = component.createKeyboardFocusTraverser())
            if (auto* next = traverser->getDefaultComponent (&component); isControl (next))
                found.addIfNotAlreadyThere ("focus falls from " + juce::String (typeid (component).name()) + " to " + name (*next));
    }

    for (auto* child : component.getChildren())
        findFocusTakers (*child, found);
}

/** Walks the visible controls under `component` and names those without an explanation, and whatever findFocusTakers() finds.
    @param component  Where to start. @param root  The window's content. @param skip  A component not to look into (the pad). @param missing  Receives the names. */
inline void findUnexplained (juce::Component& component, const juce::Component* root, const juce::Component* skip, juce::StringArray& missing)
{
    if (&component == root)
        findFocusTakers (component, missing);

    for (auto* child : component.getChildren())
    {
        if (child == skip || ! child->isVisible() || child->getWidth() == 0)
            continue;

        const bool control = dynamic_cast<juce::Button*> (child) != nullptr || dynamic_cast<juce::ComboBox*> (child) != nullptr
                             || dynamic_cast<juce::Slider*> (child) != nullptr || dynamic_cast<juce::TextEditor*> (child) != nullptr
                             || dynamic_cast<ScrubField*> (child) != nullptr || dynamic_cast<Dial*> (child) != nullptr;
        if (control && dynamic_cast<juce::HyperlinkButton*> (child) == nullptr
            && findHelp (*child, child->getLocalBounds().getCentre(), root).text.isEmpty())
            missing.add (child->getTitle() + " / " + child->getName() + " / " + juce::String (typeid (*child).name()) + " @ " + child->getBounds().toString() + " in " + juce::String (typeid (component).name()));

        if (! control)
            findUnexplained (*child, root, skip, missing);
    }
}

/** @return The link with the author's name, or nullptr. Every plug-in's window has it in its lower left corner.
    @param component  Where to look. */
inline AuthorLink* findAuthorLink (juce::Component& component)
{
    for (auto* child : component.getChildren())
    {
        if (auto* link = dynamic_cast<AuthorLink*> (child); link != nullptr && link->isVisible())
            return link;
        if (auto* link = findAuthorLink (*child))
            return link;
    }
    return nullptr;
}
}
