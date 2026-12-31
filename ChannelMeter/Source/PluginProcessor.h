// SPDX-FileCopyrightText: 2026 Trond Lossius
// SPDX-License-Identifier: AGPL-3.0-or-later

/** @file PluginProcessor.h
    @brief ChannelMeter's processor: notes the peak of every channel and leaves the audio alone. */

#pragma once

#include "tlos/TrackChannels.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <array>
#include <atomic>

/** A level meter for up to 64 channels. It has no parameters and nothing to save. Channel numbers are the track's. */
class ChannelMeterAudioProcessor final : public juce::AudioProcessor
{
public:
    static constexpr int kChannels = 64;   ///< Most channels.

    /** Creates the processor. */
    ChannelMeterAudioProcessor();

    /** @return Whether the buses can be used: the same layout in and out, up to 64 channels. @param layouts  The buses. */
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    /** Notes which track channel each channel is. */
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    /** Nothing to release. */
    void releaseResources() override {}
    /** Notes the peaks; the audio stays as it is. */
    void processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) override;
    /** The same while bypassed: a meter goes on showing what passes. */
    void processBlockBypassed (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) override { processBlock (buffer, midi); }

    /** @return The peak of a track channel since the last call, linear. @param channel  Zero-based. */
    float takePeak (int channel) noexcept { return recent[(size_t) channel].exchange (0.0f); }
    /** @return The highest peak of a track channel since it was last cleared. @param channel  Zero-based. */
    float getHeldPeak (int channel) const noexcept { return held[(size_t) channel].load(); }
    /** Forgets the held peaks. */
    void clearHeldPeaks() noexcept;

    /** @return The window. */
    juce::AudioProcessorEditor* createEditor() override;
    /** @return True. */
    bool hasEditor() const override { return true; }
    /** @return The plug-in's name. */
    const juce::String getName() const override { return "ChannelMeter"; }
    /** @return False. */
    bool acceptsMidi() const override { return false; }
    /** @return False. */
    bool producesMidi() const override { return false; }
    /** @return Zero: nothing is delayed or held. */
    double getTailLengthSeconds() const override { return 0.0; }
    /** @return One: there are no programs. */
    int getNumPrograms() override { return 1; }
    /** @return Zero. */
    int getCurrentProgram() override { return 0; }
    /** No programs to choose. */
    void setCurrentProgram (int) override {}
    /** @return An empty name. */
    const juce::String getProgramName (int) override { return {}; }
    /** No programs to rename. */
    void changeProgramName (int, const juce::String&) override {}
    /** Nothing to save. */
    void getStateInformation (juce::MemoryBlock&) override {}
    /** Nothing to restore. */
    void setStateInformation (const void*, int) override {}

private:
    std::array<int, kChannels> trackOf {};                 ///< The track channel of each of the plug-in's.
    std::array<std::atomic<float>, kChannels> recent {};   ///< Peaks since the window last asked.
    std::array<std::atomic<float>, kChannels> held {};     ///< Peaks since they were cleared (they outlive the window).

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChannelMeterAudioProcessor)
};
