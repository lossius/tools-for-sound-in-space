// SPDX-FileCopyrightText: 2026 Trond Lossius
// SPDX-License-Identifier: AGPL-3.0-or-later

/** @file SpatialProcessorSetups.cpp
    @brief Channel labels, setups and the default layout that follows the track's channel count. */

#include "tlos/SpatialProcessor.h"
#include "tlos/Parameters.h"
#include "tlos/Polar.h"
#include "tlos/PositionIO.h"
#include "tlos/Setups.h"

namespace tlos
{
namespace
{
/** State property names of one kind (sources or speakers). */
struct KindKeys
{
    juce::Identifier labels;      ///< The channel labels, 64 entries joined with '|'.
    juce::Identifier setupName;   ///< Name of the setup last applied.
    juce::Identifier signature;   ///< What the positions looked like right after it.
    juce::Identifier count;       ///< How many channels the signature covers.
    juce::Identifier defaultFor;  ///< Channel count of the track the default was made for; absent once a setup was chosen.
};

/** @return The names for speakers or sources. */
const KindKeys& keys (bool speakers)
{
    static const KindKeys source { "sourceLabels", "sourceSetupName", "sourceSetupSignature", "sourceSetupCount", "sourceDefaultFor" };
    static const KindKeys speaker { "speakerLabels", "speakerSetupName", "speakerSetupSignature", "speakerSetupCount", "speakerDefaultFor" };
    return speakers ? speaker : source;
}
}

juce::String SpatialProcessor::getLabel (bool speakers, int index) const
{
    const auto all = juce::StringArray::fromTokens (apvts.state.getProperty (keys (speakers).labels).toString(), "|", {});
    return all[index];
}

void SpatialProcessor::setLabels (bool speakers, const juce::StringArray& labels)
{
    juce::StringArray kept;
    bool any = false;
    for (int i = 0; i < std::min (labels.size(), kMaxChannels); ++i)
    {
        kept.add (labels[i].removeCharacters ("|").trim().substring (0, kMaxLabelLength));
        any = any || kept[i].isNotEmpty();
    }

    if (any)
        apvts.state.setProperty (keys (speakers).labels, kept.joinIntoString ("|"), nullptr);
    else
        apvts.state.removeProperty (keys (speakers).labels, nullptr);
}

juce::File SpatialProcessor::getSetupFolder (bool speakers) const
{
   #if JUCE_MAC
    const auto base = juce::File::getSpecialLocation (juce::File::userHomeDirectory).getChildFile ("Library/Audio/Presets");
   #else
    const auto base = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory);
   #endif
    return base.getChildFile ("Trond Lossius").getChildFile (speakers ? getOutputNoun() + "s" : juce::String ("Sources"));
}

juce::StringArray SpatialProcessor::getOutputSetupTexts() const { return setups::builtInSpeakerLayouts(); }

std::vector<setups::Setup> SpatialProcessor::getSetups (bool speakers) const
{
    // With heights the plug-in's own layouts also place sources (a bed with its height channels).
    auto all = setups::parseAll (speakers || usesHeight() ? getOutputSetupTexts() : setups::builtInSpeakerLayouts());

    // Virtual speakers belong to a speaker layout of a plug-in that has them.
    if (! speakers || ! supportsVirtualSpeakers())
        all.erase (std::remove_if (all.begin(), all.end(), [] (const setups::Setup& s) { return s.manualVirtual; }), all.end());

    // Flattened layouts with height channels are for sources only: the speaker plug-ins work in one plane.
    if (speakers || usesHeight())
        all.erase (std::remove_if (all.begin(), all.end(), [] (const setups::Setup& s) { return s.sourcesOnly; }), all.end());

    return all;
}

juce::String SpatialProcessor::getDefaultOutputSetup (int channels) const
{
    switch (channels)
    {
        case 2:  return "Stereo";
        case 4:  return "Quad";
        case 6:  return "5.1 (SMPTE order)";
        case 8:  return "Octagon, symmetric";
        default: return {};
    }
}

juce::String SpatialProcessor::positionSignature (bool speakers, int count) const
{
    const auto value = [this] (const juce::String& id) { return juce::String (apvts.getRawParameterValue (id)->load(), 3); };
    const auto columns = speakers ? getSpeakerColumns() : getSourceColumns();

    juce::String signature;
    for (int i = 0; i < count; ++i)
    {
        signature << value (speakers ? params::speakerId (i, 'x') : params::sourceId (i, 'x')) << ' '
                  << value (speakers ? params::speakerId (i, 'y') : params::sourceId (i, 'y'));
        for (const auto& c : columns)
            signature << ' ' << value (c.idFor (i));
        if (speakers && isSpeakerExcluded (i))
            signature << " x";
        signature << ' ' << getLabel (speakers, i) << ';';
    }
    return signature;
}

void SpatialProcessor::rememberSetup (bool speakers, const juce::String& name, int count, int defaultFor)
{
    const auto& k = keys (speakers);
    if (defaultFor > 0)
        count = kMaxChannels; // a change to any channel, also one not in use, ends the following of the track
    apvts.state.setProperty (k.setupName, name, nullptr);
    apvts.state.setProperty (k.count, count, nullptr);
    apvts.state.setProperty (k.signature, positionSignature (speakers, count), nullptr);
    if (defaultFor > 0)
        apvts.state.setProperty (k.defaultFor, defaultFor, nullptr);
    else
        apvts.state.removeProperty (k.defaultFor, nullptr);
}

void SpatialProcessor::forgetSetup (bool speakers)
{
    const auto& k = keys (speakers);
    for (const auto* key : { &k.labels, &k.setupName, &k.count, &k.signature, &k.defaultFor })
        apvts.state.removeProperty (*key, nullptr);
}

juce::String SpatialProcessor::getSetupName (bool speakers) const
{
    const auto& k = keys (speakers);
    const auto name = apvts.state.getProperty (k.setupName).toString();
    if (name.isNotEmpty() && positionSignature (speakers, (int) apvts.state.getProperty (k.count)) == apvts.state.getProperty (k.signature).toString())
        return name;

    return "Custom";
}

juce::Result SpatialProcessor::applySetup (bool speakers, const setups::Setup& setup, io::ImportReport& report)
{
    const auto xml = juce::XmlDocument::parse (setup.xml);
    if (xml == nullptr)
        return juce::Result::fail ("The setup is not valid XML.");

    const auto result = io::loadSetup (*this, speakers ? io::Kind::Speakers : io::Kind::Sources, *xml, report);
    if (result.failed())
        return result;

    if (! speakers)
        layoutWasReset (true, false); // for example ViMiC's sources face the middle

    rememberSetup (speakers, setup.name, std::min (setup.channels, kMaxChannels), 0);
    refreshLayout();
    return result;
}

void SpatialProcessor::applyDefaultSetup (bool speakers)
{
    const int channels = speakers ? getActiveSpeakers() : getActiveSources();
    const int track = std::min (speakers ? getTotalNumOutputChannels() : getTotalNumInputChannels(), kMaxChannels);
    if (channels <= 0)
        return;

    const auto wanted = speakers ? getDefaultOutputSetup (channels) : juce::String();
    for (const auto& setup : speakers ? getSetups (true) : std::vector<setups::Setup>())
        if (setup.name == wanted && setup.channels == channels)
        {
            const auto xml = juce::XmlDocument::parse (setup.xml);
            io::ImportReport report;
            // The counts are left alone: a default must not stop the channels of a wider track from being used.
            if (xml != nullptr && io::loadSetup (*this, io::Kind::Speakers, *xml, report, false).wasOk())
            {
                rememberSetup (true, setup.name, channels, track);
                return;
            }
        }

    if (speakers)
    {
        setExcludedSpeakers ({});
        for (const auto& c : getSpeakerColumns())
            for (int i = 0; i < channels; ++i)
                setParameterValue (c.idFor (i), (float) c.defaultValue);
    }

    resetLayoutToRings (! speakers, speakers);
    rememberSetup (speakers, "Ring", channels, track);
}

void SpatialProcessor::followChannelCount()
{
    bool changed = false;
    for (const bool speakers : { false, true })
    {
        const auto& k = keys (speakers);
        const int defaultFor = (int) apvts.state.getProperty (k.defaultFor);
        const int track = std::min (speakers ? getTotalNumOutputChannels() : getTotalNumInputChannels(), kMaxChannels);
        if (defaultFor <= 0 || track <= 0 || track == defaultFor)
            continue;

        if (positionSignature (speakers, (int) apvts.state.getProperty (k.count)) != apvts.state.getProperty (k.signature).toString())
        {
            apvts.state.removeProperty (k.defaultFor, nullptr); // the user has made it their own
            continue;
        }

        applyDefaultSetup (speakers);
        changed = true;
    }

    if (changed)
        refreshLayout();
}

void SpatialProcessor::applySourceRing()
{
    setLabels (false, {});
    resetLayoutToRings (true, false);
    rememberSetup (false, "Ring", getActiveSources(), 0);
}

void SpatialProcessor::applyFrontArc()
{
    const int n = getActiveSources();
    const double radius = 0.25 * getRoomHalfExtent();

    for (int i = 0; i < n; ++i)
    {
        const double azimuth = n == 1 ? 0.0 : 60.0 - 120.0 * i / (n - 1); // the first source on the left
        const auto p = fromPolar (azimuth, radius);
        setParameterValue (params::sourceId (i, 'x'), (float) p.x);
        setParameterValue (params::sourceId (i, 'y'), (float) p.y);
        if (usesHeight())
            setParameterValue (params::sourceId (i, 'z'), 0.0f);
    }

    setLabels (false, {});
    layoutWasReset (true, false);
    rememberSetup (false, "Front arc", n, 0);
    refreshLayout();
}
}
