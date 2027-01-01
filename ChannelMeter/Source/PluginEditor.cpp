// SPDX-FileCopyrightText: 2026 Trond Lossius
// SPDX-License-Identifier: AGPL-3.0-or-later

/** @file PluginEditor.cpp
    @brief ChannelMeter's window. */

#include "PluginEditor.h"

namespace colours = tlos::colours;

ChannelMeterAudioProcessorEditor::Meters::Meters (ChannelMeterAudioProcessor& owner) : processor (owner)
{
    setTooltip ("The thin line is the highest peak of each channel. Click to clear them.");
}

void ChannelMeterAudioProcessorEditor::Meters::refresh (int channelCount)
{
    bool changed = channelCount != count;
    count = channelCount;
    for (int i = 0; i < count; ++i)
    {
        const auto n = (size_t) i;
        const float level = std::max (tlos::meterLevel (processor.takePeak (i)), levels[n] - 0.05f);
        const float peak = tlos::meterLevel (processor.getHeldPeak (i));
        changed = changed || ! juce::exactlyEqual (level, levels[n]) || ! juce::exactlyEqual (peak, peaks[n]);
        levels[n] = level;
        peaks[n] = peak;
    }
    if (changed)
        repaint();
}

void ChannelMeterAudioProcessorEditor::Meters::clearPeaks()
{
    processor.clearHeldPeaks();
    peaks.fill (0.0f);
    repaint();
}

juce::Rectangle<int> ChannelMeterAudioProcessorEditor::Meters::getColumn (int channel) const noexcept
{
    const int inRow = channel % kPerRow;
    return { kScaleWidth + inRow * kStripWidth + inRow / kGroupSize * kGroupGap, (channel / kPerRow) * (kStripHeight + kBankGap),
             kStripWidth, kStripHeight };
}

void ChannelMeterAudioProcessorEditor::Meters::paint (juce::Graphics& g)
{
    g.setFont (tlos::uiFont (11.0f));
    for (int i = 0; i < count; ++i)
    {
        auto column = getColumn (i);
        if (i % kPerRow == 0)
        {
            g.setColour (colours::muted);
            for (const int db : { -3, -12, -24, -48 })
                g.drawText (juce::String (db), 0, column.getY() + kNumberHeight - db * kMeterHeight / (int) tlos::kMeterRangeDb - 7,
                            kScaleWidth - 3, 14, juce::Justification::centredRight);
        }
        g.setColour (colours::muted);
        g.drawText (juce::String (i + 1), column.removeFromTop (kNumberHeight), juce::Justification::centred);

        const juce::Rectangle<float> track ((float) column.getCentreX() - 4.0f, (float) column.getY(), 8.0f, (float) kMeterHeight);
        tlos::paintMeter (g, track, levels[(size_t) i]);
        if (const float peak = peaks[(size_t) i]; peak > 0.0f)
        {
            g.setColour (tlos::meterColour ((peak - 1.0f) * tlos::kMeterRangeDb));
            g.fillRect (track.getX(), track.getBottom() - track.getHeight() * peak, track.getWidth(), 2.0f);
        }
    }
}

ChannelMeterAudioProcessorEditor::ChannelMeterAudioProcessorEditor (ChannelMeterAudioProcessor& owner)
    : juce::AudioProcessorEditor (owner), meter (owner), meters (owner)
{
    addAndMakeVisible (meters);
    addAndMakeVisible (authorLink);
    setResizable (false, false);
    refresh();
    startTimerHz (30);
    tlos::keepKeyboardFocusOff (*this);
}

ChannelMeterAudioProcessorEditor::~ChannelMeterAudioProcessorEditor()
{
    stopTimer();
}

void ChannelMeterAudioProcessorEditor::refresh()
{
    const int count = juce::jlimit (1, ChannelMeterAudioProcessor::kChannels, meter.getTotalNumInputChannels());
    meters.refresh (count);
    if (count == shownChannels)
        return;

    shownChannels = count;
    const int across = std::min (count, kPerRow), rows = (count + kPerRow - 1) / kPerRow;
    const int width = 2 * kMargin + kScaleWidth + across * kStripWidth + (across - 1) / kGroupSize * kGroupGap;
    const int height = kHeaderHeight + rows * kStripHeight + (rows - 1) * kBankGap + 8 + tlos::AuthorLink::kHeight + kMargin / 2;
    setSize (std::max (kMinWidth, width), height);
    resized();   // the size may be unchanged
    repaint();
}

void ChannelMeterAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (colours::background);
    auto top = getLocalBounds().reduced (kMargin, 0).removeFromTop (kHeaderHeight);
    g.setColour (colours::text);
    g.setFont (tlos::uiFont (15.0f, true));
    g.drawText ("ChannelMeter", top, juce::Justification::centredLeft);
    g.setColour (colours::muted);
    g.setFont (tlos::uiFont (11.0f));
    g.drawText (juce::String (shownChannels) + (shownChannels == 1 ? " channel" : " channels"), top, juce::Justification::centredRight);
}

void ChannelMeterAudioProcessorEditor::resized()
{
    authorLink.setBounds (kMargin, getHeight() - kMargin / 2 - tlos::AuthorLink::kHeight, tlos::AuthorLink::kWidth, tlos::AuthorLink::kHeight);
    meters.setBounds (kMargin, kHeaderHeight, getWidth() - 2 * kMargin, authorLink.getY() - 8 - kHeaderHeight);
}
