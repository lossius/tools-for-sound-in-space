// SPDX-FileCopyrightText: 2026 Trond Lossius
// SPDX-License-Identifier: AGPL-3.0-or-later

/** @file PluginEditor.h
    @brief ChannelCheck's window: a row per channel with its meter, map and T, M, S. */

#pragma once

#include "PluginProcessor.h"
#include "tlos/Controls.h"
#include "tlos/Help.h"
#include "tlos/LookAndFeel.h"

#include <juce_audio_utils/juce_audio_utils.h>

#include <memory>
#include <vector>

/** One channel: number, meter, where its sound came from (a returning instance) and T, M, S. */
class ChannelRow final : public juce::Component
{
public:
    static constexpr int kHeight = 26;          ///< Height of a row.
    static constexpr int kNumberWidth = 34;     ///< Width of the number.
    static constexpr int kCameWidth = 150;      ///< Width of the map column.
    static constexpr float kRangeDb = 60.0f;    ///< The meter shows -60..0 dBFS.

    /** Creates the row. @param processor  The processor. @param channel  Zero-based. */
    ChannelRow (ChannelCheckAudioProcessor& processor, int channel);

    /** Brings the meter and the buttons up to date. @param showMap  Whether the map column is shown. @param cameFrom  Its text.
        @param sounding  Whether this channel is being tested. */
    void refresh (bool showMap, const juce::String& cameFrom, bool sounding);

    /** @return The text of the map column. */
    const juce::String& getCameFrom() const noexcept { return came; }
    /** @return The test button. */
    juce::TextButton& getTestButton() noexcept { return test; }
    /** @return The mute button. */
    juce::TextButton& getMuteButton() noexcept { return mute; }
    /** @return The solo button. */
    juce::TextButton& getSoloButton() noexcept { return solo; }

    /** Draws the number, the meter and the map. */
    void paint (juce::Graphics& g) override;
    /** Places the buttons. */
    void resized() override;

private:
    /** Flips a switch parameter in one gesture. @param id  Its ID. */
    void toggle (const juce::String& id);

    ChannelCheckAudioProcessor& processor;   ///< The processor.
    int channel;                             ///< Zero-based.
    tlos::LetterButton test { "T", tlos::colours::testOn };   ///< Tests this channel.
    tlos::LetterButton mute { "M", tlos::colours::muteOn };   ///< Mutes it.
    tlos::LetterButton solo { "S", tlos::colours::soloOn };   ///< Solos it.
    float level = 0.0f;                      ///< Meter, 0..1.
    bool map = false;                        ///< Whether the map column is shown.
    bool active = false;                     ///< Whether this channel is being tested.
    juce::String came;                       ///< Text of the map column.
};

/** The window. */
class ChannelCheckAudioProcessorEditor final : public juce::AudioProcessorEditor,
                                               private juce::Timer
{
public:
    static constexpr int kWidth = 520;          ///< Width of the window.
    static constexpr int kMargin = 12;          ///< Space round the content.
    static constexpr int kHeaderHeight = 108;   ///< Height above the rows.
    static constexpr int kHelpHeight = 56;      ///< Height of the Hints row.
    static constexpr int kRowsAtStart = 16;     ///< Most rows the window opens with.

    /** Creates the window. @param processor  The processor. */
    explicit ChannelCheckAudioProcessorEditor (ChannelCheckAudioProcessor& processor);
    /** Stops the timer. */
    ~ChannelCheckAudioProcessorEditor() override;

    /** Brings everything up to date (the timer does this). */
    void refresh();

    /// @name Parts (used by the tests)
    /// @{
    ChannelRow& getRow (int channel) noexcept { return *rows[(size_t) channel]; }   ///< A row.
    juce::TextButton& getTestAllButton() noexcept { return testAll; }               ///< Test all / Stop.
    tlos::SegmentedSwitch& getRoleSwitch() noexcept { return roleSwitch; }          ///< Alone / Send / Return.
    juce::ComboBox& getSenderMenu() noexcept { return senderMenu; }                 ///< The sender followed.
    const juce::String& getNotice() const noexcept { return notice; }               ///< The line of warnings.
    juce::Label& getHostLayoutLabel() noexcept { return hostLayout; }               ///< What the host says the track is.
    tlos::HelpBar& getHelpBar() noexcept { return helpBar; }                        ///< Hints.
    /// @}

    /** Draws the background, the title and the notice. */
    void paint (juce::Graphics& g) override;
    /** Lays out the window. */
    void resized() override;
    /** Explains what the mouse is over. */
    void mouseMove (const juce::MouseEvent& e) override;
    /** The same on entering. */
    void mouseEnter (const juce::MouseEvent& e) override { mouseMove (e); }

private:
    /** Follows the parameters and the meters. */
    void timerCallback() override { refresh(); }

    /** @return The window height that shows a number of rows. @param rowCount  The rows. */
    static int heightFor (int rowCount) noexcept;

    /** @return The map column's text for a returned channel. @param channel  Zero-based. */
    juce::String cameFrom (int channel) const;

    ChannelCheckAudioProcessor& checker;   ///< The processor.
    tlos::ScopedLook look { *this };         ///< The family's look.
    std::unique_ptr<tlos::CountMenu> countMenu;   ///< Number of channels.
    tlos::SegmentedSwitch roleSwitch { "Role" };  ///< Alone / Send / Return.
    juce::TextButton testAll { "Test all" };      ///< One pass through all channels.
    juce::ComboBox senderMenu;                    ///< The sender to follow (Return only).
    juce::Label hostLayout;                       ///< The speaker layout the host gave the plug-in.
    std::vector<std::uint64_t> senderIds;         ///< Identities of the menu's items.
    juce::String senderNames;                     ///< The menu's items, to notice changes.
    juce::Component list;                         ///< Holds the rows.
    juce::Viewport viewport;                      ///< Scrolls them.
    std::vector<std::unique_ptr<ChannelRow>> rows;   ///< One per possible channel.
    tlos::HelpBar helpBar;                        ///< The Hints switch and explanation.
    juce::String notice;                          ///< Warnings and what came back nowhere.
    int shownRows = 0;                            ///< Rows laid out.

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChannelCheckAudioProcessorEditor)
};
