// SPDX-FileCopyrightText: 2026 Trond Lossius
// SPDX-License-Identifier: AGPL-3.0-or-later

/** @file PluginProcessor.h
    @brief ChannelCheck: meters, test signals, mute and solo per channel, and a channel map between two instances. */

#pragma once

#include "channelcheck/Detector.h"
#include "channelcheck/LinkRegistry.h"
#include "tlos/TestSignal.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <array>
#include <atomic>
#include <memory>
#include <vector>

/** The processor. The audio passes through unchanged unless something is muted, soloed or tested. */
class ChannelCheckAudioProcessor final : public juce::AudioProcessor
{
public:
    /** What an instance does besides testing. */
    enum class Role
    {
        Alone = 0,   ///< Meters and tests only.
        Send,        ///< Its tests can be followed by returning instances.
        Return       ///< Follows a sender and shows where its channels arrive.
    };

    /** A sender as shown in the menu of a returning instance. */
    struct SenderChoice
    {
        std::uint64_t id = 0;   ///< Its identity.
        juce::String name;      ///< Its track, numbered if two have the same name.
    };

    static constexpr double kGapSeconds = 1.0;          ///< Silence between bursts, long enough for delayed returns.
    static constexpr double kSingleTestSeconds = 30.0;  ///< A test of one channel stops by itself after this.

    /** @return The parameter ID of the number of channels. */
    static juce::String countId() { return "numChannels"; }
    /** @return The parameter ID of a channel's mute. @param channel  Zero-based. */
    static juce::String muteId (int channel) { return "mute" + juce::String (channel + 1); }
    /** @return The parameter ID of a channel's solo. @param channel  Zero-based. */
    static juce::String soloId (int channel) { return "solo" + juce::String (channel + 1); }

    /** Creates the processor. */
    ChannelCheckAudioProcessor();
    /** Leaves the list of senders. */
    ~ChannelCheckAudioProcessor() override;

    /// @name juce::AudioProcessor
    /// @{
    /** @return The plug-in name. */
    const juce::String getName() const override { return "ChannelCheck"; }
    /** Sets up the test signal. @param sampleRate  In Hz. @param blockSize  Not used. */
    void prepareToPlay (double sampleRate, int blockSize) override;
    /** Nothing to release. */
    void releaseResources() override {}
    /** @return Whether there are 1 to 64 channels in and out. @param layouts  The layout asked about. */
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    /** Passes the audio through, with mute, solo and tests. @param buffer  The block. @param midi  Not used. */
    void processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) override;
    /** Does nothing but end a test. @param buffer  Left as it is. @param midi  Not used. */
    void processBlockBypassed (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) override;
    using juce::AudioProcessor::processBlock;
    using juce::AudioProcessor::processBlockBypassed;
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
    /** Takes the track name for the menu of senders. @param properties  From the host. */
    void updateTrackProperties (const TrackProperties& properties) override;
    /// @}

    /** @return The parameters. */
    juce::AudioProcessorValueTreeState& getValueTreeState() noexcept { return apvts; }

    /** @return The number of channels in use: the setting, limited to the track's channels. */
    int getActiveChannels() const noexcept;

    /// @name What the host says the track is (message thread)
    /// @{
    /** @return One line: the speaker layout the host gave the plug-in, or that it named none. */
    juce::String getHostLayoutText() const;
    /** @return What that means: for a named layout, the order the plug-in gets the channels in. */
    juce::String getHostLayoutExplanation() const;
    /// @}

    /** @return What this instance does. */
    Role getRole() const noexcept { return (Role) role.load(); }
    /** Sets what this instance does; a running test stops. @param newRole  The role. */
    void setRole (Role newRole);

    /** @return Whether the hints are shown. */
    bool getShowHints() const { return (bool) apvts.state.getProperty ("showHints", false); }
    /** Shows or hides the hints. @param show  Whether to show them. */
    void setShowHints (bool show) { apvts.state.setProperty ("showHints", show, nullptr); }

    /// @name Testing (message thread)
    /// @{
    /** Tests one channel until stopped (at most kSingleTestSeconds); -1 stops. @param channel  Zero-based. */
    void setTestChannel (int channel) noexcept;
    /** Starts one pass through all channels, or stops it. A returning instance asks its sender to do it. */
    void toggleTestAll() noexcept;
    /** @return The channel this instance is testing, or -1. */
    int getTestChannel() const noexcept;
    /** @return Whether this instance, or the sender it follows, is running a pass. */
    bool isTestingAll() const noexcept;
    /// @}

    /// @name The link (message thread)
    /// @{
    /** @return The senders there are. */
    std::vector<SenderChoice> getSenders() const;
    /** @return The sender followed: the chosen one, or the only one there is; 0 if neither. */
    std::uint64_t getLinkedSender() const noexcept;
    /** Chooses the sender to follow. @param id  Its identity. */
    void setChosenSender (std::uint64_t id);
    /** @return This instance's identity. */
    std::uint64_t getIdentity() const noexcept { return identity; }
    /** @return The channel map (filled while this is a returning instance). */
    const channelcheck::Detector& getDetector() const noexcept { return *detector; }
    /** @return The name of the host's track, empty if unknown. */
    juce::String getTrackName() const { return trackName; }
    /// @}

    /** @return The highest output sample of a channel since the last call, then forgets it. @param channel  Zero-based. */
    float takePeak (int channel) noexcept { return peaks[(size_t) channel].exchange (0.0f); }

private:
    /** @return The parameters: the count, then mute and solo of every channel. */
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    /** Claims or frees the slot in the list of senders, to match the role. */
    void updateSlot();

    /** Audio thread. Takes up what the message thread and, for a sender, its followers asked for. */
    void takeRequests() noexcept;

    /** Audio thread. Starts or stops a pass through all channels. */
    void togglePass() noexcept;

    juce::AudioProcessorValueTreeState apvts;   ///< The parameters and the session state.
    std::atomic<float>* countValue = nullptr;   ///< The number of channels.
    std::array<std::atomic<float>*, tlos::kMaxChannels> muteValues {};   ///< Mute per channel.
    std::array<std::atomic<float>*, tlos::kMaxChannels> soloValues {};   ///< Solo per channel.
    std::array<float, tlos::kMaxChannels> gains {};   ///< Mute and solo gain reached at the end of the last block.
    std::array<std::atomic<float>, tlos::kMaxChannels> peaks {};   ///< Output peaks for the meters.

    std::uint64_t identity;                 ///< Names this instance to the others.
    std::atomic<int> role { 0 };            ///< The Role.
    std::atomic<int> slot { -1 };           ///< Slot in the list of senders while sending.
    std::atomic<std::uint64_t> chosen { 0 };   ///< The sender chosen to follow.
    juce::String trackName;                 ///< The name of the host's track.

    tlos::TestSignal testSignal;            ///< The generator (audio thread).
    std::atomic<std::uint32_t> request { 0 };   ///< Serial (16 bits) and command of the message thread.
    std::uint32_t requestSeen = 0;          ///< The last request taken up (audio thread).
    std::atomic<std::uint32_t> passSeen { 0 };   ///< The last pass request of a follower taken up.
    std::uint32_t pass = 0;                 ///< Number of the current pass (audio thread).
    std::int64_t singleSamples = 0;         ///< How long the test of one channel has run (audio thread).
    std::atomic<std::uint32_t> playing { 0 };   ///< Channel + 1, and bit 8 for a pass: what is shown.
    std::unique_ptr<channelcheck::Detector> detector = std::make_unique<channelcheck::Detector>();   ///< The map.

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChannelCheckAudioProcessor)
};
