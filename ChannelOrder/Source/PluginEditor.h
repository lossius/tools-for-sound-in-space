// SPDX-FileCopyrightText: 2026 Trond Lossius
// SPDX-License-Identifier: AGPL-3.0-or-later

/** @file PluginEditor.h
    @brief ChannelOrder's window: the orders, and a row per input saying which output it goes to. */

#pragma once

#include "PluginProcessor.h"
#include "tlos/Controls.h"
#include "tlos/Help.h"
#include "tlos/LookAndFeel.h"

#include <juce_audio_utils/juce_audio_utils.h>

#include <memory>
#include <vector>

/** One channel of the track: the input, the speaker, and the output it goes to; for a custom order a menu of outputs. */
class OrderRow final : public juce::Component
{
public:
    static constexpr int kMenuWidth = 74;   ///< Width of the menu of outputs.

    /** Creates the row. @param channel  The zero-based input. */
    explicit OrderRow (int channel);

    /** Brings the row up to date. @param output  The zero-based output. @param label  The speaker, or empty.
        @param inFormat  Whether the channel is part of the chosen format or custom order.
        @param menuOutputs  Channels to offer in the menu; 0 hides it. */
    void refresh (int output, const juce::String& label, bool inFormat, int menuOutputs);

    /** @return The row as text: input, speaker, arrow, output. */
    juce::String getText() const;
    /** @return The menu of outputs. */
    juce::ComboBox& getMenu() noexcept { return menu; }

    /** Draws the row. */
    void paint (juce::Graphics& g) override;
    /** Places the menu. */
    void resized() override;

private:
    int channel;              ///< The input.
    int output;               ///< The output it goes to.
    juce::String speaker;     ///< Its label.
    bool part = true;         ///< Whether the order says anything about it.
    juce::ComboBox menu;      ///< Chooses the output of a custom order.
};

/** The window. */
class ChannelOrderAudioProcessorEditor final : public juce::AudioProcessorEditor,
                                               private juce::Timer
{
public:
    static constexpr int kWidth = 440;          ///< Width of the window.
    static constexpr int kMargin = 12;          ///< Space round the content.
    static constexpr int kHeaderHeight = 176;   ///< Height above the rows.
    static constexpr int kRowHeight = 19;       ///< Height of a row.
    static constexpr int kGroupSize = 8;        ///< Rows in a block.
    static constexpr int kBlocksAcross = 3;     ///< Most blocks side by side.
    static constexpr int kBlockWidth = 138;     ///< Width of a block.
    static constexpr int kCaptionHeight = 16;   ///< Height of the In and Out captions under each row of blocks.
    static constexpr int kBlockGap = 8;         ///< Space between two rows of blocks.
    static constexpr int kHelpHeight = 56;      ///< Height of the Hints row.

    /** Creates the window. @param processor  The processor. */
    explicit ChannelOrderAudioProcessorEditor (ChannelOrderAudioProcessor& processor);
    /** Stops the timer. */
    ~ChannelOrderAudioProcessorEditor() override;

    /** Brings everything up to date (the timer does this). */
    void refresh();

    /// @name Parts (used by the tests)
    /// @{
    juce::ComboBox& getFormatMenu() noexcept { return formatMenu; }          ///< The format.
    juce::ComboBox& getFromMenu() noexcept { return fromMenu; }              ///< The order in.
    juce::ComboBox& getToMenu() noexcept { return toMenu; }                  ///< The order out.
    juce::TextButton& getSwapButton() noexcept { return swap; }              ///< Exchanges them.
    tlos::SegmentedSwitch& getRoleSwitch() noexcept { return roleSwitch; }   ///< Alone / Before / After.
    juce::ComboBox& getBeforeMenu() noexcept { return beforeMenu; }          ///< The Before followed.
    juce::String getRowText (int input) const { return rows[(size_t) input]->getText(); }   ///< The row of an input.
    juce::Rectangle<int> getRowBounds (int input) const { return rows[(size_t) input]->getBounds(); }   ///< Where it is.
    juce::ComboBox& getOutputMenu (int input) noexcept { return rows[(size_t) input]->getMenu(); }   ///< Its menu.
    const juce::String& getNotice() const noexcept { return notice; }        ///< What to know.
    tlos::HelpBar& getHelpBar() noexcept { return helpBar; }                 ///< Hints.
    /// @}

    /** Draws the background, the captions and the notice. */
    void paint (juce::Graphics& g) override;
    /** Lays out the window. */
    void resized() override;
    /** Explains what the mouse is over. */
    void mouseMove (const juce::MouseEvent& e) override;
    /** The same on entering. */
    void mouseEnter (const juce::MouseEvent& e) override { mouseMove (e); }

private:
    /** Follows the parameters and the link. */
    void timerCallback() override { refresh(); }

    /** Sizes the window for the number of channels. */
    void fitWindow();

    /** Sets a parameter in one gesture. @param id  Its ID. @param value  In its units. */
    void setParameter (const juce::String& id, int value);

    /** @return The lines under the menus. */
    juce::String noticeText() const;

    ChannelOrderAudioProcessor& order;        ///< The processor.
    tlos::ScopedLook look { *this };          ///< The family's look.
    juce::ComboBox formatMenu;                ///< The format.
    juce::ComboBox fromMenu;                  ///< The order in.
    juce::ComboBox toMenu;                    ///< The order out.
    juce::TextButton swap { "Swap" };         ///< Exchanges them.
    tlos::SegmentedSwitch roleSwitch { "Link" };   ///< Alone / Before / After.
    juce::ComboBox beforeMenu;                ///< The Before to follow (After only).
    std::vector<std::uint64_t> beforeIds;     ///< Identities of its items.
    juce::String beforeNames;                 ///< Its items, to notice changes.
    int listedFormat = -1;                    ///< The format whose orders the menus hold.
    std::vector<std::unique_ptr<OrderRow>> rows;   ///< One per possible input.
    tlos::HelpBar helpBar;                    ///< The Hints switch and explanation.
    tlos::AuthorLink authorLink;              ///< The author's name, lower left.
    juce::String notice;                      ///< What to know.
    int shownRows = 0;                        ///< Rows laid out.

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChannelOrderAudioProcessorEditor)
};
