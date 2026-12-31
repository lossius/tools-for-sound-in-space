// SPDX-FileCopyrightText: 2026 Trond Lossius
// SPDX-License-Identifier: AGPL-3.0-or-later

/** @file PluginEditor.cpp
    @brief ChannelOrder's window. */

#include "PluginEditor.h"

ChannelOrderAudioProcessorEditor::ChannelOrderAudioProcessorEditor (ChannelOrderAudioProcessor& processor)
    : juce::AudioProcessorEditor (processor)
{
    setSize (520, 300);
}
