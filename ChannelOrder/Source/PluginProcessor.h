// SPDX-FileCopyrightText: 2026 Trond Lossius
// SPDX-License-Identifier: AGPL-3.0-or-later

/** @file PluginProcessor.h
    @brief ChannelOrder: puts a track's channels into the order a plug-in wants, and back again. */

#pragma once

#include "channelorder/Link.h"
#include "channelorder/Orders.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <array>
#include <atomic>

/** The processor. The output is always a permutation of the input; a new instance changes nothing. */
class ChannelOrderAudioProcessor final : public juce::AudioProcessor
{
public:
    /** What an instance does in a pair. */
    enum class Role
    {
        Alone = 0,   ///< Reorders as set.
        Before,      ///< Reorders as set, and can be followed.
        After        ///< Follows a Before and does the opposite.
    };

    /** A Before as shown in the menu of an After. */
    struct Choice
    {
        std::uint64_t id = 0;   ///< Its identity.
        juce::String name;      ///< Its track, numbered if two have the same name.
    };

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
    /** Leaves the list of Befores. */
    ~ChannelOrderAudioProcessor() override;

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
    /** Passes the audio through, and tells a following After. @param buffer  Left as it is. @param midi  Not used. */
    void processBlockBypassed (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) override;
    using juce::AudioProcessor::processBlock;
    using juce::AudioProcessor::processBlockBypassed;
    /** Takes the track name for the menu of Befores. @param properties  From the host. */
    void updateTrackProperties (const TrackProperties& properties) override;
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
    /** Exchanges the order in and the order out. One undo step. */
    void swapOrders();
    /** @return Whether the hints are shown. */
    bool getShowHints() const { return (bool) apvts.state.getProperty ("showHints", false); }
    /** Shows or hides the hints. @param show  Whether to show them. */
    void setShowHints (bool show) { apvts.state.setProperty ("showHints", show, nullptr); }
    /** Gives an output of the custom order an input; the output that had it takes the old one. One undo step.
        @param output  Zero-based. @param input  Zero-based. */
    void assignCustom (int output, int input);

    /// @name The pair (message thread)
    /// @{
    /** @return What this instance does. */
    Role getRole() const noexcept { return (Role) role.load(); }
    /** Sets what this instance does. @param newRole  The role. */
    void setRole (Role newRole);
    /** @return The Befores there are. */
    std::vector<Choice> getBefores() const;
    /** Chooses the Before to follow. @param id  Its identity. */
    void setChosenBefore (std::uint64_t id);
    /** @return The Before followed: the chosen or joined one (for a duplicated pair, its copy), or without one the only one;
        0 if it is not there. */
    std::uint64_t getFollowed() const noexcept;
    /** @return Whether the followed Before is bypassed by the host. */
    bool isFollowedBypassed() const noexcept;
    /** @return Whether the followed Before's track has another number of channels. */
    bool channelCountsDiffer() const noexcept;
    /** @return This instance's identity. */
    std::uint64_t getIdentity() const noexcept { return identity; }
    /// @}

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

    /** An order, the channels it needs, and whether the Before it came from is bypassed. */
    struct Wanted
    {
        channelorder::Mapping mapping = channelorder::identity();   ///< The order.
        int needed = 0;                                            ///< Channels it needs.
        bool bypassed = false;                                     ///< Whether to pass through for now.
    };

    /** @return What is to be applied: the chosen order, or for an After the opposite of the Before's. */
    Wanted wantedMapping() const noexcept;
    /** @return Whether the followed Before could be read. @param announced  Filled with what it does. */
    bool readFollowed (channelorder::Announced& announced) const noexcept;
    /** Keeps a copy of what the followed Before does, for when it is not there. */
    void keepCopy (const channelorder::Mapping& mapping, int needed) const noexcept;
    /** Says what this instance does, if it is a Before. @param bypassed  Whether the host has it bypassed. */
    void announce (bool bypassed) noexcept;
    /** Claims or frees the slot in the list of Befores, to match the role. */
    void updateSlot();

    juce::AudioProcessorValueTreeState apvts;   ///< The parameters and the session state.
    std::atomic<float>* formatValue = nullptr;   ///< The format.
    std::atomic<float>* fromValue = nullptr;     ///< The order in.
    std::atomic<float>* toValue = nullptr;       ///< The order out.
    std::array<std::atomic<float>*, channelorder::kChannels> mapValues {};   ///< The custom order.

    std::uint64_t identity;                 ///< Names this instance to the others.
    std::atomic<int> role { 0 };            ///< The Role.
    std::atomic<int> slot { -1 };           ///< Slot in the list of Befores while Before.
    std::atomic<int> afterSlot { -1 };      ///< Slot in the list of Afters while After.
    mutable std::atomic<std::uint64_t> chosen { 0 };   ///< The Before chosen, or joined by itself.
    mutable std::atomic<bool> duplicated { false };   ///< Whether this After is a copy of another, and looks for its copy of the Before.
    juce::String trackName;                 ///< The name of the host's track.
    mutable std::array<std::atomic<std::uint8_t>, channelorder::kChannels> copy;   ///< What was last followed.
    mutable std::atomic<int> copyNeeded { 0 };   ///< The channels that needs.

    std::array<int, channelorder::kChannels> trackOf {};    ///< Track channel of each of the plug-in's channels.
    std::array<int, channelorder::kChannels> pluginOf {};   ///< The plug-in's channel of each track channel.

    juce::AudioBuffer<float> scratch;   ///< A copy of the input (audio thread).
    channelorder::Mapping current = channelorder::identity();    ///< What is heard (audio thread).
    channelorder::Mapping previous = channelorder::identity();   ///< What is faded away from (audio thread).
    int fadeLength = 960;               ///< Samples of the cross-fade.
    int fadeAt = -1;                    ///< Samples into the fade, -1 while none (audio thread).
    bool fresh = true;                  ///< Whether the next block starts without a fade (audio thread).

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChannelOrderAudioProcessor)
};
