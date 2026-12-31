// SPDX-FileCopyrightText: 2026 Trond Lossius
// SPDX-License-Identifier: AGPL-3.0-or-later

/** @file PluginProcessor.h
    @brief ChannelOrder: puts a track's channels into the order a plug-in wants, and back again. */

#pragma once

#include "channelorder/Orders.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <array>
#include <atomic>

/** The processor. The output is always a permutation of the input; a new instance changes nothing. */
class ChannelOrderAudioProcessor final : public juce::AudioProcessor
{
public:
    static constexpr double kFadeSeconds = 0.02;   ///< Length of the cross-fade when the order changes.

    /** @return The parameter ID of the format (the named ones, then "Custom"). */
    static juce::String formatId() { return "format"; }
    /** @return The parameter ID of the order the signal arrives in. */
    static juce::String fromId() { return "from"; }
    /** @return The parameter ID of the order it leaves in. */
    static juce::String toId() { return "to"; }
    /** @return The parameter ID of the custom order's input for an output. @param output  Zero-based. */
    static juce::String mapId (int output) { return "map" + juce::String (output + 1); }
    /** @return The format index that means a custom order. */
    static int customFormat() { return (int) channelorder::formats().size(); }

    /** Creates the processor. */
    ChannelOrderAudioProcessor();

    /// @name juce::AudioProcessor
    /// @{
    /** @return The plug-in name. */
    const juce::String getName() const override { return "ChannelOrder"; }
    /** Makes room for the reordering. @param sampleRate  In Hz. @param blockSize  Usual block length. */
    void prepareToPlay (double sampleRate, int blockSize) override;
    /** Nothing to release. */
    void releaseResources() override {}
    /** @return Whether there are 1 to 64 channels, as many out as in. @param layouts  The layout asked about. */
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    /** Reorders the channels. @param buffer  The block. @param midi  Not used. */
    void processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) override;
    using juce::AudioProcessor::processBlock;
    /** @return 0: there is no tail. */
    double getTailLengthSeconds() const override { return 0.0; }
    /** @return false. */
    bool acceptsMidi() const override { return false; }
    /** @return false. */
    bool producesMidi() const override { return false; }
    /** @return A new window. */
    juce::AudioProcessorEditor* createEditor() override;
    /** @return true. */
    bool hasEditor() const override { return true; }
    /** @return 1. */
    int getNumPrograms() override { return 1; }
    /** @return 0. */
    int getCurrentProgram() override { return 0; }
    /** There are no programs. @param index  Not used. */
    void setCurrentProgram (int index) override { juce::ignoreUnused (index); }
    /** @return Nothing. @param index  Not used. */
    const juce::String getProgramName (int index) override { juce::ignoreUnused (index); return {}; }
    /** There are no programs. @param index  Not used. @param name  Not used. */
    void changeProgramName (int index, const juce::String& name) override { juce::ignoreUnused (index, name); }
    /** Saves parameters and session state. @param destination  Where to. */
    void getStateInformation (juce::MemoryBlock& destination) override;
    /** Restores them. @param data  Saved state. @param size  Its length. */
    void setStateInformation (const void* data, int size) override;
    /// @}

    /** @return The parameters. */
    juce::AudioProcessorValueTreeState& getValueTreeState() noexcept { return apvts; }

    /** @return The reordering applied from the next block; identity while passing through. */
    channelorder::Mapping getMapping() const noexcept;
    /** @return Whether the chosen order needs channels the track does not have. */
    bool isTooNarrow() const noexcept;
    /** Chooses a format, with its first order on both sides. @param format  An index; customFormat() for custom. */
    void setFormat (int format);
    /** Gives an output of the custom order an input; the output that had it takes the old one. One undo step.
        @param output  Zero-based. @param input  Zero-based. */
    void assignCustom (int output, int input);

private:
    /** @return The parameters. */
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    /** @return The track's channels. */
    int trackWidth() const noexcept;
    /** @return The custom order as set, identity if it is not a permutation. */
    channelorder::Mapping customMapping() const noexcept;
    /** @return The order chosen, whether or not it fits the track. */
    channelorder::Mapping chosenMapping() const noexcept;
    /** @return Whether a mapping can be applied to the track. @param mapping  It. @param needed  Channels its order needs. */
    bool fits (const channelorder::Mapping& mapping, int needed) const noexcept;
    /** @return The channels the chosen format needs; 0 for custom. */
    int neededChannels() const noexcept;

    juce::AudioProcessorValueTreeState apvts;   ///< The parameters and the session state.
    std::atomic<float>* formatValue = nullptr;   ///< The format.
    std::atomic<float>* fromValue = nullptr;     ///< The order in.
    std::atomic<float>* toValue = nullptr;       ///< The order out.
    std::array<std::atomic<float>*, channelorder::kChannels> mapValues {};   ///< The custom order.

    juce::AudioBuffer<float> scratch;   ///< A copy of the input (audio thread).
    channelorder::Mapping current = channelorder::identity();    ///< What is heard (audio thread).
    channelorder::Mapping previous = channelorder::identity();   ///< What is faded away from (audio thread).
    int fadeLength = 960;               ///< Samples of the cross-fade.
    int fadeAt = -1;                    ///< Samples into the fade, -1 while none (audio thread).
    bool fresh = true;                  ///< Whether the next block starts without a fade (audio thread).

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChannelOrderAudioProcessor)
};
