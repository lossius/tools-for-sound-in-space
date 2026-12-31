// SPDX-FileCopyrightText: 2026 Trond Lossius
// SPDX-License-Identifier: AGPL-3.0-or-later

/** @file VecPan3DParameters.h
    @brief The host parameters that belong to VecPan3D: the centre radius and the height of every source and speaker. */

#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "tlos/Limits.h"
#include "tlos/Parameters.h"

#include <memory>

namespace vecpan3d::params
{
/** ID of the centre radius parameter (metres). Part of saved sessions: never change it. */
inline const juce::String kCentreRadiusId { "centreRadius" };

/** Largest centre radius in metres. */
inline constexpr float kMaxCentreRadius = 5.0f;
/** Default centre radius in metres. */
inline constexpr float kDefaultCentreRadius = 0.5f;

/** @return The plugin's own parameters: the centre radius (global) and `src<N>z` / `spk<N>z`, the heights above the listener's ears
    (part of saved sessions: never change the IDs). */
inline tlos::params::PluginParameters createParameters()
{
    tlos::params::PluginParameters parameters;
    parameters.global.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { kCentreRadiusId, 1 }, "Centre Radius",
                                                                              juce::NormalisableRange<float> (0.0f, kMaxCentreRadius), kDefaultCentreRadius,
                                                                              juce::AudioParameterFloatAttributes().withLabel ("m")));
    const auto height = [] (const juce::String& id, const juce::String& name)
    {
        return std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { id, 1 }, name,
                                                            juce::NormalisableRange<float> (-tlos::params::kCoordRange, tlos::params::kCoordRange), 0.0f,
                                                            juce::AudioParameterFloatAttributes().withLabel ("m"));
    };
    for (int i = 0; i < tlos::kMaxChannels; ++i)
    {
        parameters.perSource.push_back (height (tlos::params::sourceId (i, 'z'), "Source " + juce::String (i + 1) + " Z"));
        parameters.perSpeaker.push_back (height (tlos::params::speakerId (i, 'z'), "Speaker " + juce::String (i + 1) + " Z"));
    }
    return parameters;
}
}
