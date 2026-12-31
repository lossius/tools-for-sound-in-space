// SPDX-FileCopyrightText: 2026 Trond Lossius
// SPDX-License-Identifier: AGPL-3.0-or-later

/** @file Meter.cpp
    @brief The vertical channel meter. */

#include "tlos/Meter.h"

#include <juce_audio_basics/juce_audio_basics.h>

namespace tlos
{
namespace
{
/** @return The gradient over a track from `bottom` (-60 dB) to `top` (0 dB). @param bottom  Its y. @param top  Its y. */
juce::ColourGradient meterGradient (float bottom, float top)
{
    const juce::Colour green (0xff5fd38d), yellow (0xfff0d04b), orange (0xfff08c3c);
    juce::ColourGradient gradient (green, 0.0f, bottom, colours::muteOn, 0.0f, top, false);
    const auto at = [] (float db) { return (double) ((db + kMeterRangeDb) / kMeterRangeDb); };
    gradient.addColour (at (-24.0f), green);
    gradient.addColour (at (-12.0f), yellow);
    gradient.addColour (at (-6.0f), orange);
    gradient.addColour (at (-3.0f), colours::muteOn);
    return gradient;
}
} // namespace

float meterLevel (float peak) noexcept
{
    return juce::jlimit (0.0f, 1.0f, (juce::Decibels::gainToDecibels (peak, -kMeterRangeDb) + kMeterRangeDb) / kMeterRangeDb);
}

juce::Colour meterColour (float db) noexcept
{
    return meterGradient (0.0f, 1.0f).getColourAtPosition (juce::jlimit (0.0, 1.0, (double) ((db + kMeterRangeDb) / kMeterRangeDb)));
}

void paintMeter (juce::Graphics& g, juce::Rectangle<float> track, float level)
{
    g.setColour (colours::inset);
    g.fillRoundedRectangle (track, 2.0f);
    if (level > 0.0f)
    {
        g.setGradientFill (meterGradient (track.getBottom(), track.getY()));
        g.fillRect (track.withTop (track.getBottom() - track.getHeight() * level));
    }
    g.setColour (colours::muted.withAlpha (0.6f));
    for (const float db : { -12.0f, -3.0f })
        g.fillRect (track.getCentreX() - 7.0f, track.getY() - db / kMeterRangeDb * track.getHeight(), 14.0f, 1.0f);
}
} // namespace tlos
