// SPDX-FileCopyrightText: 2026 Trond Lossius
// SPDX-License-Identifier: AGPL-3.0-or-later

/** @file PluginProcessor.cpp
    @brief ChannelOrder's processor. */

#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
using channelorder::Mapping;

constexpr const char* kStateTag = "ChannelOrder";   ///< Tag of the saved state; keep it.
}

ChannelOrderAudioProcessor::ChannelOrderAudioProcessor()
    : juce::AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                             .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, kStateTag, createLayout())
{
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
    const int in = layouts.getMainInputChannelSet().size();
    return in > 0 && in <= channelorder::kChannels && layouts.getMainOutputChannelSet().size() == in;
}

void ChannelOrderAudioProcessor::prepareToPlay (double sampleRate, int blockSize)
{
    scratch.setSize (channelorder::kChannels, std::max (blockSize, 1));
    fadeLength = std::max (1, juce::roundToInt (kFadeSeconds * sampleRate));
    fadeAt = -1;
    fresh = true;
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

bool ChannelOrderAudioProcessor::isTooNarrow() const noexcept
{
    return ! fits (chosenMapping(), neededChannels());
}

Mapping ChannelOrderAudioProcessor::getMapping() const noexcept
{
    const auto mapping = chosenMapping();
    return fits (mapping, neededChannels()) ? mapping : channelorder::identity();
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
            const int to = current[(size_t) c], from = fadeAt >= 0 ? previous[(size_t) c] : to;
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
    if (const auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destination);
}

void ChannelOrderAudioProcessor::setStateInformation (const void* data, int size)
{
    if (const auto xml = getXmlFromBinary (data, size); xml != nullptr && xml->hasTagName (kStateTag))
        apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ChannelOrderAudioProcessor();
}
