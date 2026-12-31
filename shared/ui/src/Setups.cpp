// SPDX-FileCopyrightText: 2026 Trond Lossius
// SPDX-License-Identifier: AGPL-3.0-or-later

/** @file Setups.cpp
    @brief Reading the built-in setups. */

#include "tlos/Setups.h"
#include "SpeakerSetups.h"

#include <algorithm>

namespace tlos::setups
{
Setup parse (const juce::String& text, const juce::String& fallbackName)
{
    Setup setup;
    const auto xml = juce::XmlDocument::parse (text);
    if (xml == nullptr || ! (xml->getTagName().endsWith ("Speakers") || xml->getTagName().endsWith ("Sources")))
        return setup;

    setup.name = xml->getStringAttribute ("name", fallbackName);
    setup.order = xml->getIntAttribute ("order", 50);
    setup.manualVirtual = xml->getStringAttribute ("virtual") == "manual";
    setup.sourcesOnly = xml->getStringAttribute ("use") == "sources";
    setup.xml = text;
    setup.submenu = xml->getStringAttribute ("menu");

    juce::StringArray labels;
    bool anyLabel = false;
    int ordinal = 0;
    for (auto* e : xml->getChildIterator())
    {
        if (! (e->hasTagName ("Speaker") || e->hasTagName ("Source")))
            continue;

        const int index = e->getIntAttribute ("index", ++ordinal);
        if (index < 1 || index > 64)
            continue;

        setup.channels = std::max (setup.channels, index);
        while (labels.size() < index)
            labels.add ({});
        labels.set (index - 1, e->getStringAttribute ("label"));
        anyLabel = anyLabel || e->hasAttribute ("label");
    }

    if (anyLabel)
        setup.labels = labels;
    return setup;
}

std::vector<Setup> parseAll (const juce::StringArray& texts)
{
    std::vector<Setup> all;
    for (const auto& text : texts)
        if (auto setup = parse (text); setup.name.isNotEmpty() && setup.channels > 0)
            all.push_back (std::move (setup));

    std::sort (all.begin(), all.end(), [] (const Setup& a, const Setup& b)
    {
        if (a.channels != b.channels) return a.channels < b.channels;
        if (a.order != b.order)       return a.order < b.order;
        return a.name.compareNatural (b.name) < 0;
    });
    return all;
}

juce::StringArray builtInSpeakerLayouts()
{
    juce::StringArray texts;
    for (int i = 0; i < speaker_setups::namedResourceListSize; ++i)
    {
        int size = 0;
        if (const char* data = speaker_setups::getNamedResource (speaker_setups::namedResourceList[i], size))
            texts.add (juce::String::fromUTF8 (data, size));
    }
    return texts;
}
}
