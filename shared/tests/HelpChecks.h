// SPDX-FileCopyrightText: 2026 Trond Lossius
// SPDX-License-Identifier: AGPL-3.0-or-later

/** @file HelpChecks.h
    @brief A check of the editor tests: every control has an explanation. */

#pragma once

#include "tlos/Controls.h"
#include "tlos/Help.h"

namespace tlos::test
{
/** Walks the visible controls under `component` and names those without an explanation.
    @param component  Where to start. @param root  The window's content. @param skip  A component not to look into (the pad). @param missing  Receives the names. */
inline void findUnexplained (juce::Component& component, const juce::Component* root, const juce::Component* skip, juce::StringArray& missing)
{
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
