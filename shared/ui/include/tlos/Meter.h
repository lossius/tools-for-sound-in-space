// SPDX-FileCopyrightText: 2026 Trond Lossius
// SPDX-License-Identifier: AGPL-3.0-or-later

/** @file Meter.h
    @brief The vertical channel meter of the utility plug-ins (ChannelCheck, ChannelMeter). */

#pragma once

#include "tlos/LookAndFeel.h"

namespace tlos
{
constexpr float kMeterRangeDb = 60.0f;   ///< A channel meter shows -60..0 dBFS.

/** @return A sample peak as a height on the meter, 0..1. @param peak  Linear. */
float meterLevel (float peak) noexcept;
/** @return The colour at a height of the scale: green, then through yellow and orange to red at the top. @param db  In dBFS. */
juce::Colour meterColour (float db) noexcept;
/** Draws a meter: the track, the bar in the gradient that is fixed to the scale, and marks at -12 and -3 dB.
    @param g  Where. @param track  The meter's rectangle (-60 dB at the bottom, 0 at the top). @param level  0..1, from meterLevel(). */
void paintMeter (juce::Graphics& g, juce::Rectangle<float> track, float level);
} // namespace tlos
