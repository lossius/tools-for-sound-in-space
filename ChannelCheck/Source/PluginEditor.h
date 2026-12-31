// SPDX-FileCopyrightText: 2026 Trond Lossius
// SPDX-License-Identifier: AGPL-3.0-or-later

/** @file PluginEditor.h
    @brief ChannelCheck's window: a strip per channel with its number, meter, source and M, S, T. */

#pragma once

#include "PluginProcessor.h"
#include "tlos/Controls.h"
#include "tlos/Help.h"
#include "tlos/LookAndFeel.h"
#include "tlos/Meter.h"

#include <juce_audio_utils/juce_audio_utils.h>

#include <memory>
#include <vector>

/** One channel, top to bottom: number, meter, where its sound came from (a returning instance), M, S and T. */
class ChannelStrip final : public juce::Component
{
public:
    static constexpr int kWidth = 26;           ///< Width of a strip.
    static constexpr int kNumberHeight = 16;    ///< Height of the number.
    static constexpr int kMeterHeight = 140;    ///< Height of the meter.
    static constexpr int kCameHeight = 18;      ///< Height of the source number (only in a Return).
    static constexpr int kButtonHeight = 19;    ///< Height of M, S and T.
    static constexpr int kTestGap = 6;          ///< Extra space above T.
    static constexpr float kRangeDb = tlos::kMeterRangeDb;   ///< The meter shows -60..0 dBFS.

    /** @return The height of a strip. @param withSource  Whether it has the row for the source. */
    static constexpr int heightFor (bool withSource) noexcept
    {
        return kNumberHeight + 4 + kMeterHeight + (withSource ? kCameHeight : 0) + 6 + 3 * (kButtonHeight + 3) + kTestGap;
    }
    /** @return How far below the top of a strip a level is drawn. @param db  In dBFS. */
    static float yFor (float db) noexcept;
    /** @return The meter's colour at a height of the scale: green, then through yellow and orange to red at the top. @param db  In dBFS. */
    static juce::Colour colourAt (float db) noexcept;

    /** Creates the strip. @param processor  The processor. @param channel  Zero-based. */
    ChannelStrip (ChannelCheckAudioProcessor& processor, int channel);

    /** Brings the meter and the buttons up to date. @param showSource  Whether the source row is shown. @param cameFrom  Its text.
        @param sourceList  Every source with its level, a line each. @param sounding  Whether this channel is being tested. */
    void refresh (bool showSource, const juce::String& cameFrom, const juce::String& sourceList, bool sounding);

    /** @return The source row's text: the loudest source, with a + if there are more. */
    const juce::String& getCameFrom() const noexcept { return came; }
    /** @return Every source with its level, a line each; empty if nothing came. */
    const juce::String& getSources() const noexcept { return sources; }
    /** @return The test button. */
    juce::TextButton& getTestButton() noexcept { return test; }
    /** @return The mute button. */
    juce::TextButton& getMuteButton() noexcept { return mute; }
    /** @return The solo button. */
    juce::TextButton& getSoloButton() noexcept { return solo; }

    /** Draws the number, the meter and the source. */
    void paint (juce::Graphics& g) override;
    /** Places the buttons. */
    void resized() override;

private:
    /** Flips a switch parameter in one gesture. @param id  Its ID. */
    void toggle (const juce::String& id);

    ChannelCheckAudioProcessor& processor;   ///< The processor.
    int channel;                             ///< Zero-based.
    tlos::LetterButton mute { "M", tlos::colours::muteOn };   ///< Mutes it.
    tlos::LetterButton solo { "S", tlos::colours::soloOn };   ///< Solos it.
    tlos::LetterButton test { "T", tlos::colours::testOn };   ///< Tests this channel.
    float level = 0.0f;                      ///< Meter, 0..1.
    bool withSource = false;                 ///< Whether the source row is shown.
    bool active = false;                     ///< Whether this channel is being tested.
    juce::String came;                       ///< Text of the source row.
    juce::String sources;                    ///< All sources.
};

/** The window. */
class ChannelCheckAudioProcessorEditor final : public juce::AudioProcessorEditor,
                                               private juce::Timer
{
public:
    static constexpr int kMinWidth = 460;       ///< Width the controls at the top need.
    static constexpr int kMargin = 12;          ///< Space round the content.
    static constexpr int kHeaderHeight = 118;   ///< Height above the strips.
    static constexpr int kHelpHeight = 56;      ///< Height of the Hints row.
    static constexpr int kScaleWidth = 30;      ///< Room left of the strips for the dB marks.
    static constexpr int kGroupSize = 8;        ///< Strips between two wider gaps.
    static constexpr int kGroupGap = 10;        ///< Such a gap.
    static constexpr int kPerRow = 32;          ///< Most strips in a row.
    static constexpr int kBankGap = 14;         ///< Space between two rows of strips.

    /** Creates the window. @param processor  The processor. */
    explicit ChannelCheckAudioProcessorEditor (ChannelCheckAudioProcessor& processor);
    /** Stops the timer. */
    ~ChannelCheckAudioProcessorEditor() override;

    /** Brings everything up to date (the timer does this). */
    void refresh();

    /// @name Parts (used by the tests)
    /// @{
    ChannelStrip& getStrip (int channel) noexcept { return *strips[(size_t) channel]; }   ///< A strip.
    const tlos::HelpOverlay& getSourcesCard() const noexcept { return sourcesCard; }   ///< The list of a channel's sources.
    juce::TextButton& getTestAllButton() noexcept { return testAll; }               ///< Test all / Stop.
    tlos::SegmentedSwitch& getRoleSwitch() noexcept { return roleSwitch; }          ///< Alone / Send / Return.
    juce::ComboBox& getSenderMenu() noexcept { return senderMenu; }                 ///< The sender followed.
    const juce::String& getNotice() const noexcept { return notice; }               ///< The line of warnings.
    juce::Label& getHostLayoutLabel() noexcept { return hostLayout; }               ///< What the host says the track is.
    tlos::HelpBar& getHelpBar() noexcept { return helpBar; }                        ///< Hints.
    /// @}

    /** Shows everything that arrived on a channel, with levels, beside its meter; hides the card if nothing did.
        @param channel  Zero-based, or -1 for none. */
    void showSources (int channel);

    /** Draws the background, the title, the dB marks and the notice. */
    void paint (juce::Graphics& g) override;
    /** Lays out the window. */
    void resized() override;
    /** Explains what the mouse is over. */
    void mouseMove (const juce::MouseEvent& e) override;
    /** The same on entering. */
    void mouseEnter (const juce::MouseEvent& e) override { mouseMove (e); }
    /** Takes the sources card away when the mouse leaves the window. */
    void mouseExit (const juce::MouseEvent& e) override;

private:
    /** Follows the parameters and the meters. */
    void timerCallback() override { refresh(); }

    /** Sizes the window for the number of channels and the role. */
    void fitWindow();

    /** @return Every source of a returned channel, in the order sent, "channel  (level)" a line each. @param channel  Zero-based. */
    juce::String sourcesOf (int channel) const;
    /** @return The loudest source of a returned channel, with a + if there are more; empty if none. @param channel  Zero-based. */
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
    std::vector<std::unique_ptr<ChannelStrip>> strips;   ///< One per possible channel.
    tlos::HelpOverlay sourcesCard;                ///< What arrived on the channel under the mouse.
    int cardChannel = -1;                         ///< That channel, or -1.
    tlos::HelpBar helpBar;                        ///< The Hints switch and explanation.
    tlos::AuthorLink authorLink;                  ///< The author's name, lower left.
    juce::String notice;                          ///< Warnings and what came back nowhere.
    int shownChannels = 0;                        ///< Strips laid out.
    bool shownSources = false;                    ///< Whether they have the source row.

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChannelCheckAudioProcessorEditor)
};
