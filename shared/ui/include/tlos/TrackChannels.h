// SPDX-FileCopyrightText: 2026 Trond Lossius
// SPDX-License-Identifier: AGPL-3.0-or-later

/** @file TrackChannels.h
    @brief Which track channel each of the plug-in's channels is, under the layouts where JUCE moves them. */

#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include <array>

namespace tlos
{
/** JUCE hands a plug-in the channels of a named layout in its own order, not the host's. This is the way back.
    @param set  The layout of the bus. @param wrapper  The plug-in format in use.
    @return Element i is the zero-based track channel of the plug-in's channel i; i beyond the layout. */
std::array<int, 64> trackChannels (const juce::AudioChannelSet& set, juce::AudioProcessor::WrapperType wrapper) noexcept;
} // namespace tlos
