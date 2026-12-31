// SPDX-FileCopyrightText: 2026 Trond Lossius
// SPDX-License-Identifier: AGPL-3.0-or-later

/** @file PluginProcessor.cpp
    @brief ChannelMeter's processor. */

#include "PluginProcessor.h"
#include "PluginEditor.h"

#include <cmath>

namespace
{
/** Raises a value to at least another one, without locking. @param target  The value. @param value  The other. */
void raise (std::atomic<float>& target, float value) noexcept
{
    auto current = target.load();
    while (value > current && ! target.compare_exchange_weak (current, value)) {}
}
}

ChannelMeterAudioProcessor::ChannelMeterAudioProcessor()
    : juce::AudioProcessor (BusesProperties()
                                .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                .withOutput ("Output", juce::AudioChannelSet::stereo(), true))
{
    for (int i = 0; i < kChannels; ++i)
        trackOf[(size_t) i] = i;
}

bool ChannelMeterAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet();
    return in.size() > 0 && in.size() <= kChannels && layouts.getMainOutputChannelSet() == in;
}

void ChannelMeterAudioProcessor::prepareToPlay (double, int)
{
    trackOf = tlos::trackChannels (getChannelLayoutOfBus (true, 0), wrapperType);
}

void ChannelMeterAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    const int channels = std::min ({ buffer.getNumChannels(), getTotalNumInputChannels(), kChannels });
    for (int i = 0; i < channels; ++i)
    {
        const float peak = buffer.getMagnitude (i, 0, buffer.getNumSamples());
        if (! std::isfinite (peak))
            continue;
        const auto track = (size_t) trackOf[(size_t) i];
        raise (recent[track], peak);
        raise (held[track], peak);
    }
}

void ChannelMeterAudioProcessor::clearHeldPeaks() noexcept
{
    for (auto& value : held)
        value.store (0.0f);
}

juce::AudioProcessorEditor* ChannelMeterAudioProcessor::createEditor()
{
    return new ChannelMeterAudioProcessorEditor (*this);
}

/** @return A new processor, for the plug-in wrapper. */
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ChannelMeterAudioProcessor();
}
