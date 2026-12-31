// SPDX-FileCopyrightText: 2026 Trond Lossius
// SPDX-License-Identifier: AGPL-3.0-or-later

/** @file PluginEditor.h
    @brief ChannelOrder's window. */

#pragma once

#include "PluginProcessor.h"

/** The window. */
class ChannelOrderAudioProcessorEditor final : public juce::AudioProcessorEditor
{
public:
    /** Creates the window. @param processor  Its processor. */
    explicit ChannelOrderAudioProcessorEditor (ChannelOrderAudioProcessor& processor);

private:
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChannelOrderAudioProcessorEditor)
};
