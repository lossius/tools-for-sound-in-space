// SPDX-FileCopyrightText: 2026 Trond Lossius
// SPDX-License-Identifier: AGPL-3.0-or-later

/** @file PluginProcessor.cpp
    @brief ChannelOrder's processor. */

#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "tlos/TrackChannels.h"

namespace
{
using channelorder::Mapping;

constexpr const char* kStateTag = "ChannelOrder";   ///< Tag of the saved state; keep it.

/** @return A new identity, never 0. */
std::uint64_t newIdentity()
{
    // 63 bits, so that it survives being written as text.
    return ((std::uint64_t) juce::Random::getSystemRandom().nextInt64() & 0x7fffffffffffffffu) | 1u;
}
}

ChannelOrderAudioProcessor::ChannelOrderAudioProcessor()
    : juce::AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                             .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, kStateTag, createLayout()),
      identity (newIdentity())
{
    const auto straight = channelorder::identity();
    for (size_t i = 0; i < copy.size(); ++i)
        copy[i].store (straight[i]);
    formatValue = apvts.getRawParameterValue (formatId());
    fromValue = apvts.getRawParameterValue (fromId());
    toValue = apvts.getRawParameterValue (toId());
    for (int i = 0; i < channelorder::kChannels; ++i)
        mapValues[(size_t) i] = apvts.getRawParameterValue (mapId (i));
}

juce::AudioProcessorValueTreeState::ParameterLayout ChannelOrderAudioProcessor::createLayout()
{
    juce::StringArray names;
    for (const auto& format : channelorder::formats())
        names.add (format.name);
    names.add ("Custom");

    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    const int last = (int) channelorder::kMaxOrders - 1;
    layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { formatId(), 1 }, "Format", names, 0));
    layout.add (std::make_unique<juce::AudioParameterInt> (juce::ParameterID { fromId(), 1 }, "Order In", 0, last, 0));
    layout.add (std::make_unique<juce::AudioParameterInt> (juce::ParameterID { toId(), 1 }, "Order Out", 0, last, 0));
    for (int i = 0; i < channelorder::kChannels; ++i)
        layout.add (std::make_unique<juce::AudioParameterInt> (juce::ParameterID { mapId (i), 1 }, "Custom Output " + juce::String (i + 1) + " Input",
                                                               1, channelorder::kChannels, i + 1));
    return layout;
}

bool ChannelOrderAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet();
    return in.size() > 0 && in.size() <= channelorder::kChannels && layouts.getMainOutputChannelSet() == in;
}

void ChannelOrderAudioProcessor::prepareToPlay (double sampleRate, int blockSize)
{
    scratch.setSize (channelorder::kChannels, std::max (blockSize, 1));
    fadeLength = std::max (1, juce::roundToInt (kFadeSeconds * sampleRate));
    fadeAt = -1;
    fresh = true;
    trackOf = tlos::trackChannels (getChannelLayoutOfBus (true, 0), wrapperType);
    for (int i = 0; i < channelorder::kChannels; ++i)
        pluginOf[(size_t) trackOf[(size_t) i]] = i;
}

int ChannelOrderAudioProcessor::trackWidth() const noexcept
{
    return std::min (getTotalNumInputChannels(), channelorder::kChannels);
}

Mapping ChannelOrderAudioProcessor::customMapping() const noexcept
{
    Mapping mapping;
    for (int i = 0; i < channelorder::kChannels; ++i)
        mapping[(size_t) i] = (std::uint8_t) juce::jlimit (0, channelorder::kChannels - 1, juce::roundToInt (mapValues[(size_t) i]->load()) - 1);
    return channelorder::isPermutation (mapping) ? mapping : channelorder::identity();
}

int ChannelOrderAudioProcessor::neededChannels() const noexcept
{
    const auto formats = channelorder::formats();
    const int format = juce::roundToInt (formatValue->load());
    return format >= 0 && format < (int) formats.size() ? (int) formats[(size_t) format].orders[0].speakers.size() : 0;
}

Mapping ChannelOrderAudioProcessor::chosenMapping() const noexcept
{
    const auto formats = channelorder::formats();
    const int format = juce::roundToInt (formatValue->load());
    if (format < 0 || format >= (int) formats.size())
        return customMapping();

    const auto orders = formats[(size_t) format].orders;
    const auto pick = [&orders] (const std::atomic<float>* value) -> const channelorder::Order&
    {
        return orders[(size_t) juce::jlimit (0, (int) orders.size() - 1, juce::roundToInt (value->load()))];
    };
    return channelorder::between (pick (fromValue), pick (toValue));
}

bool ChannelOrderAudioProcessor::fits (const Mapping& mapping, int needed) const noexcept
{
    const int width = trackWidth();
    if (needed > width)
        return false;
    for (int i = 0; i < width; ++i)
        if (mapping[(size_t) i] >= width)
            return false;
    return true;
}

ChannelOrderAudioProcessor::~ChannelOrderAudioProcessor()
{
    channelorder::Befores::shared().release (slot.exchange (-1));
    channelorder::Befores::afters().release (afterSlot.exchange (-1));
}

bool ChannelOrderAudioProcessor::readFollowed (channelorder::Announced& announced) const noexcept
{
    const auto& befores = channelorder::Befores::shared();
    const auto followed = getFollowed();
    if (! befores.read (befores.find (followed), announced))
        return false;
    // Join it: Befores that appear later, or load first next time, do not take its place.
    if (getRole() == Role::After && chosen.exchange (followed) != followed)
        duplicated.store (false);   // found its own Before
    return true;
}

void ChannelOrderAudioProcessor::keepCopy (const Mapping& mapping, int needed) const noexcept
{
    for (size_t i = 0; i < copy.size(); ++i)
        copy[i].store (mapping[i], std::memory_order_relaxed);
    copyNeeded.store (needed, std::memory_order_relaxed);
}

ChannelOrderAudioProcessor::Wanted ChannelOrderAudioProcessor::wantedMapping() const noexcept
{
    if (getRole() != Role::After)
        return { chosenMapping(), neededChannels(), false };

    if (channelorder::Announced announced; readFollowed (announced))
    {
        keepCopy (announced.mapping, announced.needed);
        return { channelorder::inverse (announced.mapping), announced.needed, announced.bypassed };
    }

    Mapping mapping;
    for (size_t i = 0; i < copy.size(); ++i)
        mapping[i] = copy[i].load (std::memory_order_relaxed);
    if (! channelorder::isPermutation (mapping))
        return {};
    return { channelorder::inverse (mapping), copyNeeded.load (std::memory_order_relaxed), false };
}

bool ChannelOrderAudioProcessor::isTooNarrow() const noexcept
{
    const auto wanted = wantedMapping();
    return ! fits (wanted.mapping, wanted.needed);
}

Mapping ChannelOrderAudioProcessor::getMapping() const noexcept
{
    const auto wanted = wantedMapping();
    return ! wanted.bypassed && fits (wanted.mapping, wanted.needed) ? wanted.mapping : channelorder::identity();
}

void ChannelOrderAudioProcessor::announce (bool bypassed) noexcept
{
    if (const int mine = slot.load(); mine >= 0 && trackWidth() > 0)
    {
        const auto mapping = chosenMapping();
        const int needed = neededChannels();
        // What is really done: a Before that passes through is undone by passing through.
        channelorder::Befores::shared().publish (mine, { fits (mapping, needed) ? mapping : channelorder::identity(), trackWidth(), needed, bypassed });
    }
}

void ChannelOrderAudioProcessor::processBlockBypassed (juce::AudioBuffer<float>&, juce::MidiBuffer&)
{
    announce (true);
}

void ChannelOrderAudioProcessor::setRole (Role newRole)
{
    if (newRole != getRole())
    {
        role.store ((int) newRole);
        apvts.state.setProperty ("role", (int) newRole, nullptr);
        updateSlot();
    }
}

void ChannelOrderAudioProcessor::updateSlot()
{
    auto& befores = channelorder::Befores::shared();
    auto& afters = channelorder::Befores::afters();
    if (getRole() != Role::Before)
        befores.release (slot.exchange (-1));
    if (getRole() != Role::After)
        afters.release (afterSlot.exchange (-1));

    if (getRole() == Role::Before && slot.load() < 0)
    {
        int claimed = befores.claim (identity);
        if (claimed < 0)   // a duplicated track brings the identity of the original
        {
            const auto origin = identity;
            identity = newIdentity();
            claimed = befores.claim (identity);
            befores.setOrigin (claimed, origin);
        }
        befores.setName (claimed, trackName.toStdString());
        slot.store (claimed);
    }
    if (getRole() == Role::After && afterSlot.load() < 0)
    {
        int claimed = afters.claim (identity);
        if (claimed < 0)
        {
            duplicated.store (true);
            identity = newIdentity();
            claimed = afters.claim (identity);
        }
        afterSlot.store (claimed);
    }
    if (getRole() != Role::Alone)
        apvts.state.setProperty ("identity", juce::String (identity), nullptr);
}

void ChannelOrderAudioProcessor::updateTrackProperties (const TrackProperties& properties)
{
    trackName = properties.name.value_or (juce::String());
    channelorder::Befores::shared().setName (slot.load(), trackName.toStdString());
}

std::vector<ChannelOrderAudioProcessor::Choice> ChannelOrderAudioProcessor::getBefores() const
{
    const auto befores = channelorder::Befores::shared().list();
    std::vector<Choice> choices;
    for (size_t i = 0; i < befores.size(); ++i)
    {
        auto name = juce::String::fromUTF8 (befores[i].name.c_str());
        if (name.isEmpty())
            name = "Before";

        int same = 0, earlier = 0;
        for (size_t k = 0; k < befores.size(); ++k)
            if (befores[k].name == befores[i].name)
            {
                ++same;
                earlier += k < i ? 1 : 0;
            }
        if (same > 1)
            name << " " << (earlier + 1);
        choices.push_back ({ befores[i].id, name });
    }
    return choices;
}

void ChannelOrderAudioProcessor::setChosenBefore (std::uint64_t id)
{
    chosen.store (id);
    duplicated.store (false);
    apvts.state.setProperty ("before", juce::String (id), nullptr);
}

std::uint64_t ChannelOrderAudioProcessor::getFollowed() const noexcept
{
    const auto& befores = channelorder::Befores::shared();
    const auto id = chosen.load();
    if (id == 0)
        return befores.only();
    if (duplicated.load())
        if (const auto copied = befores.findCopyOf (id); copied != 0)
            return copied;
    return befores.find (id) >= 0 ? id : 0;   // a missing choice is not replaced by another
}

bool ChannelOrderAudioProcessor::isFollowedBypassed() const noexcept
{
    channelorder::Announced announced;
    return getRole() == Role::After && readFollowed (announced) && announced.bypassed;
}

bool ChannelOrderAudioProcessor::channelCountsDiffer() const noexcept
{
    channelorder::Announced announced;
    return getRole() == Role::After && readFollowed (announced) && announced.channels != trackWidth();
}

void ChannelOrderAudioProcessor::setFormat (int format)
{
    const std::pair<juce::String, float> changes[] { { formatId(), (float) format }, { fromId(), 0.0f }, { toId(), 0.0f } };
    for (const auto& [id, value] : changes)
        apvts.getParameter (id)->beginChangeGesture();
    for (const auto& [id, value] : changes)
    {
        auto* parameter = apvts.getParameter (id);
        parameter->setValueNotifyingHost (parameter->convertTo0to1 (value));
    }
    for (const auto& [id, value] : changes)
        apvts.getParameter (id)->endChangeGesture();
}

void ChannelOrderAudioProcessor::swapOrders()
{
    auto* from = apvts.getParameter (fromId());
    auto* to = apvts.getParameter (toId());
    const float in = from->getValue(), out = to->getValue();
    from->beginChangeGesture();
    to->beginChangeGesture();
    from->setValueNotifyingHost (out);
    to->setValueNotifyingHost (in);
    from->endChangeGesture();
    to->endChangeGesture();
}

void ChannelOrderAudioProcessor::assignCustom (int output, int input)
{
    auto mapping = customMapping();
    channelorder::assign (mapping, output, input);

    std::vector<std::pair<juce::RangedAudioParameter*, float>> changes;
    for (int i = 0; i < channelorder::kChannels; ++i)
        if (juce::roundToInt (mapValues[(size_t) i]->load()) != mapping[(size_t) i] + 1)
        {
            auto* parameter = apvts.getParameter (mapId (i));
            changes.push_back ({ parameter, parameter->convertTo0to1 ((float) (mapping[(size_t) i] + 1)) });
        }
    for (const auto& [parameter, value] : changes)
        parameter->beginChangeGesture();
    for (const auto& [parameter, value] : changes)
        parameter->setValueNotifyingHost (value);
    for (const auto& [parameter, value] : changes)
        parameter->endChangeGesture();
}

void ChannelOrderAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    const juce::ScopedNoDenormals noDenormals;
    const int width = std::min (buffer.getNumChannels(), trackWidth());
    announce (false);
    const auto wanted = getMapping();

    if (fresh)
    {
        current = wanted;
        fresh = false;
    }

    for (int start = 0; start < buffer.getNumSamples();)
    {
        // A change that arrives during a fade waits for its end.
        if (fadeAt < 0 && wanted != current)
        {
            previous = current;
            current = wanted;
            fadeAt = 0;
        }

        int count = std::min (buffer.getNumSamples() - start, scratch.getNumSamples());
        if (fadeAt >= 0)
            count = std::min (count, fadeLength - fadeAt);
        if (count <= 0)
            break;   // not prepared

        for (int c = 0; c < width; ++c)
            scratch.copyFrom (c, 0, buffer, c, start, count);
        for (int c = 0; c < width; ++c)
        {
            // The orders speak of track channels; the buffer is in the plug-in's order.
            const auto track = (size_t) trackOf[(size_t) c];
            const int to = pluginOf[current[track]], from = fadeAt >= 0 ? pluginOf[previous[track]] : to;
            if (to >= width || from >= width)
                continue;   // the track has shrunk since the mapping was taken up
            if (from == to)
            {
                if (to != c)
                    buffer.copyFrom (c, start, scratch, to, 0, count);
                continue;
            }
            auto* out = buffer.getWritePointer (c, start);
            const auto* a = scratch.getReadPointer (from);
            const auto* b = scratch.getReadPointer (to);
            for (int i = 0; i < count; ++i)
                out[i] = a[i] + (b[i] - a[i]) * ((float) (fadeAt + i + 1) / (float) fadeLength);
        }

        if (fadeAt >= 0 && (fadeAt += count) >= fadeLength)
            fadeAt = -1;
        start += count;
    }
}

juce::AudioProcessorEditor* ChannelOrderAudioProcessor::createEditor()
{
    return new ChannelOrderAudioProcessorEditor (*this);
}

void ChannelOrderAudioProcessor::getStateInformation (juce::MemoryBlock& destination)
{
    if (getRole() == Role::After)
    {
        wantedMapping();   // brings the copy up to date, also before any audio has run
        juce::StringArray numbers;
        for (const auto& input : copy)
            numbers.add (juce::String ((int) input.load()));
        apvts.state.setProperty ("followed", numbers.joinIntoString (" "), nullptr);
        apvts.state.setProperty ("followedNeeds", copyNeeded.load(), nullptr);
        apvts.state.setProperty ("before", juce::String (chosen.load()), nullptr);
    }
    if (const auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destination);
}

void ChannelOrderAudioProcessor::setStateInformation (const void* data, int size)
{
    const auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr || ! xml->hasTagName (kStateTag))
        return;
    apvts.replaceState (juce::ValueTree::fromXml (*xml));

    channelorder::Befores::shared().release (slot.exchange (-1));
    channelorder::Befores::afters().release (afterSlot.exchange (-1));
    duplicated.store (false);
    role.store (juce::jlimit (0, 2, (int) apvts.state.getProperty ("role", 0)));
    chosen.store ((std::uint64_t) apvts.state.getProperty ("before", "0").toString().getLargeIntValue());
    if (const auto saved = (std::uint64_t) apvts.state.getProperty ("identity", "0").toString().getLargeIntValue(); saved != 0)
        identity = saved;

    auto numbers = juce::StringArray::fromTokens (apvts.state.getProperty ("followed").toString(), " ", "");
    Mapping mapping = channelorder::identity();
    for (int i = 0; i < std::min (numbers.size(), channelorder::kChannels); ++i)
        mapping[(size_t) i] = (std::uint8_t) juce::jlimit (0, channelorder::kChannels - 1, numbers[i].getIntValue());
    keepCopy (channelorder::isPermutation (mapping) ? mapping : channelorder::identity(), (int) apvts.state.getProperty ("followedNeeds", 0));
    updateSlot();
}

/** @return A new processor, for the plug-in wrapper. */
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ChannelOrderAudioProcessor();
}
