// SPDX-FileCopyrightText: 2026 Trond Lossius
// SPDX-License-Identifier: AGPL-3.0-or-later

/** @file PluginEditor.h
    @brief ChannelMeter's window: a meter per channel. */

#pragma once

#include "PluginProcessor.h"
#include "tlos/Controls.h"
#include "tlos/LookAndFeel.h"
#include "tlos/Meter.h"

#include <array>

/** The window. It follows the track's channel count and has a fixed size. */
class ChannelMeterAudioProcessorEditor final : public juce::AudioProcessorEditor,
                                               private juce::Timer
{
public:
    static constexpr int kMargin = 12;          ///< Space round the content.
    static constexpr int kHeaderHeight = 34;    ///< Height of the title.
    static constexpr int kScaleWidth = 22;      ///< Room left of the meters for the dB marks.
    static constexpr int kStripWidth = 20;      ///< Width of a channel.
    static constexpr int kGroupSize = 8;        ///< Channels between two wider gaps.
    static constexpr int kGroupGap = 10;        ///< Such a gap.
    static constexpr int kPerRow = 32;          ///< Most channels in a row.
    static constexpr int kNumberHeight = 16;    ///< Height of the channel number.
    static constexpr int kMeterHeight = 140;    ///< Height of a meter.
    static constexpr int kStripHeight = kNumberHeight + kMeterHeight;   ///< Height of a channel.
    static constexpr int kBankGap = 12;         ///< Space between two rows of channels.
    static constexpr int kMinWidth = 200;       ///< Width the title needs.

    /** All the meters, with their numbers and marks. A click clears the held peaks. */
    class Meters final : public juce::Component,
                         public juce::SettableTooltipClient
    {
    public:
        /** Creates the meters. @param processor  The processor. */
        explicit Meters (ChannelMeterAudioProcessor& processor);

        /** Takes the new peaks and lets the bars fall. @param channelCount  Channels to show. */
        void refresh (int channelCount);
        /** Forgets the held peaks. */
        void clearPeaks();

        /** @return The bar of a channel, 0..1. @param channel  Zero-based. */
        float getLevel (int channel) const noexcept { return levels[(size_t) channel]; }
        /** @return The held peak of a channel, 0..1. @param channel  Zero-based. */
        float getHeld (int channel) const noexcept { return peaks[(size_t) channel]; }
        /** @return Where a channel is drawn. @param channel  Zero-based. */
        juce::Rectangle<int> getColumn (int channel) const noexcept;

        /** Draws the marks, the numbers and the meters. */
        void paint (juce::Graphics& g) override;
        /** Clears the held peaks. */
        void mouseDown (const juce::MouseEvent&) override { clearPeaks(); }

    private:
        ChannelMeterAudioProcessor& processor;                          ///< The processor.
        std::array<float, ChannelMeterAudioProcessor::kChannels> levels {};   ///< The bars.
        std::array<float, ChannelMeterAudioProcessor::kChannels> peaks {};    ///< The held peaks.
        int count = 0;                                                  ///< Channels shown.
    };

    /** Creates the window. @param processor  The processor. */
    explicit ChannelMeterAudioProcessorEditor (ChannelMeterAudioProcessor& processor);
    /** Stops the timer. */
    ~ChannelMeterAudioProcessorEditor() override;

    /** Brings everything up to date (the timer does this). */
    void refresh();
    /** @return The meters (used by the tests). */
    Meters& getMeters() noexcept { return meters; }

    /** Draws the background and the title. */
    void paint (juce::Graphics& g) override;
    /** Lays out the window. */
    void resized() override;

private:
    /** Follows the audio. */
    void timerCallback() override { refresh(); }

    ChannelMeterAudioProcessor& meter;        ///< The processor.
    tlos::ScopedLook look { *this };          ///< The family's look.
    Meters meters;                            ///< The meters.
    tlos::AuthorLink authorLink;              ///< The author's name, lower left.
    juce::TooltipWindow tooltips { this };    ///< Says that a click clears the peaks (there is no Hints switch).
    int shownChannels = 0;                    ///< Channels the window is sized for.

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChannelMeterAudioProcessorEditor)
};
