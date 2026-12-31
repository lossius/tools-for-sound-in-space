// SPDX-FileCopyrightText: 2026 Trond Lossius
// SPDX-License-Identifier: AGPL-3.0-or-later

/** @file PluginEditor.cpp
    @brief Creates the shared editor with VecPan3D's pad. */

#include "PluginEditor.h"
#include "VecPan3DParameters.h"

VecPan3DAudioProcessorEditor::VecPan3DAudioProcessorEditor (VecPan3DAudioProcessor& p)
    : SpatialEditor (p, std::make_unique<VecPan3DField> (p), "Speaker triangles")
{
    centreSlider.setTooltip ("Centre radius: within this distance of the listener, a source is blended towards an even share over all speakers, "
                             "so that a source moving through the centre does not jump from one side to the other. "
                             "0 = off: only a source exactly at the listener is shared equally.");
    addPanningDial ("Centre radius", centreSlider);

    const auto action = p.getSpeakerAction();
    sphereButton.setButtonText (action->title);
    sphereButton.setTooltip (action->tooltip);
    sphereButton.onClick = action->run;
    addPanningButton (sphereButton);

    auto* parameter = p.getValueTreeState().getParameter (vecpan3d::params::kCentreRadiusId);
    jassert (parameter != nullptr);
    centreAttachment = std::make_unique<juce::SliderParameterAttachment> (*parameter, centreSlider, nullptr);

    // After the attachment, which installs its own text functions: two decimals and the unit.
    centreSlider.textFromValueFunction = [] (double v) { return juce::String (v, 2) + " m"; };
    centreSlider.valueFromTextFunction = [] (const juce::String& text) { return text.getDoubleValue(); };
    centreSlider.updateText();
}
