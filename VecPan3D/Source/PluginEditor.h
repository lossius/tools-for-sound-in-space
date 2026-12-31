// SPDX-FileCopyrightText: 2026 Trond Lossius
// SPDX-License-Identifier: AGPL-3.0-or-later

/** @file PluginEditor.h
    @brief VecPan3D's editor window: the shared editor with VecPan3D's pad. */

#pragma once

#include "PluginProcessor.h"
#include "VecPan3DField.h"
#include "tlos/SpatialEditor.h"

/** VecPan3D's editor window. All the controls of the family come from tlos::SpatialEditor; VecPan3D adds its pad (with the view
    switch), the Centre radius dial and "Place speakers on sphere". */
class VecPan3DAudioProcessorEditor final : public tlos::SpatialEditor
{
public:
    /** Creates the editor for `processor`. */
    explicit VecPan3DAudioProcessorEditor (VecPan3DAudioProcessor& processor);

    /// @name Access to the controls (used by the tests)
    /// @{
    juce::Slider& getCentreRadiusSlider() noexcept { return centreSlider; }   ///< The centre radius slider.
    juce::TextButton& getSphereButton() noexcept { return sphereButton; }     ///< "Place speakers on sphere".
    VecPan3DField& getPad() noexcept { return static_cast<VecPan3DField&> (getField()); }  ///< The pad.
    /// @}

private:
    juce::Slider centreSlider;                                              ///< Centre radius in metres.
    juce::TextButton sphereButton { "Place speakers on sphere" };           ///< Moves the speakers to the reference sphere.
    std::unique_ptr<juce::SliderParameterAttachment> centreAttachment;      ///< Ties the slider to its parameter.

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VecPan3DAudioProcessorEditor)
};
