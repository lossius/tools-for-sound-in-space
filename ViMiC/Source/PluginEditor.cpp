// SPDX-FileCopyrightText: 2026 Trond Lossius
// SPDX-License-Identifier: AGPL-3.0-or-later

/** @file PluginEditor.cpp
    @brief Creates the shared editor with ViMiC's pad and the settings of the model. */

#include "PluginEditor.h"
#include "ViMiCParameters.h"

#include <cmath>

ViMiCAudioProcessorEditor::ViMiCAudioProcessorEditor (ViMiCAudioProcessor& p)
    : SpatialEditor (p, std::make_unique<ViMiCField> (p), "Microphone patterns"), vimicProcessor (p), absorptionPanel (p)
{
    namespace ids = vimic::params;
    auto& apvts = p.getValueTreeState();

    // The settings are in tabs (a section of the plugin is a tab): Sound (with the delay) and Room (with the walls), then the shared Layout and OSC tab.
    addSettingsSection ("Sound");

    // Distance law.
    addSettingsGroup ("Distance");
    lawBox.addItem ("Inverse", 1);
    lawBox.addItem ("Exponential", 2);
    lawBox.setTooltip ("How the level falls with the distance between a source and a microphone. Inverse: 1 / d^q (q = 1 is the free field). "
                       "Exponential: a fixed number of dB per metre.");
    lawAttachment = std::make_unique<juce::ComboBoxParameterAttachment> (*apvts.getParameter (ids::kDistanceLawId), lawBox, nullptr);
    addSettingsRow ("Distance law", lawBox);

    addSliderRow ("Distance exponent", ids::kDistancePowerId, "", 2, "The exponent q of the inverse law: 1 is the free field; 2 falls faster, 0 gives no distance attenuation.");
    addSliderRow ("Decrease per metre", ids::kDistanceDbId, " dB", 1, "The exponential law: how many dB the level falls for every metre of distance.");
    addSliderRow ("Minimum distance", ids::kMinDistanceId, " m", 2, "Distances shorter than this count as this long, so that a source close to a microphone is never amplified.");

    addSettingsGroup ("Patterns");
    addSliderRow ("Microphone exponent", ids::kMicPowerId, "", 2, "The exponent w of the microphone pattern: more than 1 makes every pattern artificially sharper.");
    addSliderRow ("Source exponent", ids::kSourcePowerId, "", 2, "The exponent of the sources' radiation pattern: more than 1 makes every source pattern sharper. Only matters for sources whose pattern is below 1 (not omni).");
    polarityButton.setButtonText ("Restrict polarity (global)");
    polarityButton.setTooltip ("Off: microphones with a rear lobe (figure-8, hypercardioid) give anti-phase signals for sound from behind. On: those are removed.");
    polarityAttachment = std::make_unique<juce::ButtonParameterAttachment> (*apvts.getParameter (ids::kMicPolarityId), polarityButton, nullptr);
    addSettingsRow ("Polarity", polarityButton);
    addSettingsGroup ("Levels");
    addSliderRow ("Direct sound gain", ids::kDirectGainId, " dB", 1, "The gain of the direct sound.");
    addSliderRow ("Output gain", ids::kOutputGainId, " dB", 1, "The gain of all the microphone signals.");

    // Delay (the same tab as the sound).
    addSettingsGroup ("Delay");
    delayBox.addItem ("Relative, smooth", 1);
    delayBox.addItem ("Relative, cross-fade", 2);
    delayBox.addItem ("Absolute, Doppler", 3);
    delayBox.addItem ("Absolute, cross-fade", 4);
    delayBox.setTooltip ("Relative: only the differences between the delays to the microphones are rendered (no latency to speak of; a moving source gives small pitch shifts between the channels). "
                         "Absolute: the true time of flight (a moving source is shifted in pitch: Doppler).\n"
                         "Smooth: a changing delay is read with an interpolation. Cross-fade: a delay stays as it is until the new one is further away than the fade threshold, and then the two fade into each other "
                         "(good for sources that move a little or jump; a source that moves all the time gives a series of fades). Switching may click.");
    delayAttachment = std::make_unique<juce::ComboBoxParameterAttachment> (*apvts.getParameter (ids::kDelayModeId), delayBox, nullptr);
    // The menu of four is two choices: what the delays are relative to, and how a change of delay is rendered. The menu stays as the parameter's control (not shown); the switches drive it.
    delayReference.addItem ("Relative", 1);
    delayReference.addItem ("Absolute", 2);
    delayReference.setTooltip ("Relative: only the differences between the delays to the microphones are rendered (no latency to speak of). Absolute: the true time of flight.");
    delayChange.addItem ("Smooth", 1);
    delayChange.addItem ("Cross-fade", 2);
    delayChange.setTooltip ("Smooth: a changing delay is read with an interpolation (a moving source is shifted in pitch when the delay is absolute: Doppler). "
                            "Cross-fade: a delay stays as it is until the new one is further away than the fade threshold, and then the two fade into each other.");
    const auto chooseDelay = [this]
    {
        if (! syncingDelay)
            delayBox.setSelectedId (1 + (delayReference.getSelectedId() == 2 ? 2 : 0) + (delayChange.getSelectedId() == 2 ? 1 : 0), juce::sendNotificationSync);
    };
    delayReference.onChange = chooseDelay;
    delayChange.onChange = chooseDelay;
    addSettingsRow ("Delays are", delayReference);
    addSettingsRow ("Changes are", delayChange);
    addSliderRow ("Fade threshold", ids::kFadeThresholdId, " ms", 2, "Cross-fade: how far a path's delay has to be from the one in use before it fades to the new one. A larger value gives fewer fades and less accurate delays.");
    addSliderRow ("Fade time", ids::kFadeTimeId, " ms", 0, "Cross-fade: how long a fade takes.");

    // The fade sliders only do something in the cross-fade modes (the menu also calls this when the host changes the parameter).
    delayBox.onChange = [this] { updateFadeSliders(); };
    lawBox.onChange = [this] { updateFadeSliders(); };
    fadeTimer.callback = [this] { updateFadeSliders(); };
    fadeTimer.startTimerHz (5);
    updateFadeSliders();
    addSliderRow ("Temperature", ids::kTemperatureId, " C", 1, "The temperature of the air, which sets the speed of sound and so the delays.");

    // The room and the walls (one tab): the reflections and what the walls do to them.
    addSettingsSection ("Room");
    reflectionBox.addItem ("Reflections: off", 1);
    reflectionBox.addItem ("Reflections: 1st order (6)", 2);
    reflectionBox.addItem ("Reflections: 2nd order (24)", 3);
    reflectionBox.setTooltip ("The early reflections of the shoebox room, as the paths of the images of every source in the walls. Each one is rendered for every microphone, so the cost "
                              "grows with the order. There is no late reverb: use an external reverb on the outputs.");
    reflectionAttachment = std::make_unique<juce::ComboBoxParameterAttachment> (*apvts.getParameter (ids::kReflOrderId), reflectionBox, nullptr);
    // The reflections and the size of the room are essential: they are in the Panning card of the main window (the "Room" card), not in the tabs.
    addRoomDial ("Width", ids::kRoomWidthId, "The size of the room along x. The room is centred on the listener (the origin) and is always drawn on the pad.");
    addRoomDial ("Depth", ids::kRoomDepthId, "The size of the room along y (front to back).");
    addRoomDial ("Height", ids::kRoomHeightId, "The height of the room, from the floor to the ceiling. Sources and microphones are at their own heights between them.");
    addPanningControl (reflectionBox);
    addSettingsGroup ("Reflections");
    addSliderRow ("1st order gain", ids::kRefl1GainId, " dB", 1, "The gain of the reflections that have hit one wall.");
    addSliderRow ("2nd order gain", ids::kRefl2GainId, " dB", 1, "The gain of the reflections that have hit two walls.");
    addSliderRow ("Render threshold", ids::kThresholdId, " dB", 0, "Reflections weaker than this are left out, which saves processing time. The lowest value keeps them all.");
    if (auto* threshold = getSlider (ids::kThresholdId))
    {
        threshold->textFromValueFunction = [] (double v) { return v <= (double) ids::kThresholdOff + 0.05 ? juce::String ("off") : juce::String (juce::roundToInt (v)) + " dB"; };
        threshold->updateText();
    }
    addSliderRow ("Air absorption", ids::kAirCutoffId, " Hz", 0, "The cut-off of the 2nd-order low-pass that gives every reflection the damping of the air.");

    addSettingsGroup ("Walls");
    addSliderRow ("Low / mid crossover", ids::kLowMidId, " Hz", 0, "Where the low and the middle absorption band meet.");
    addSliderRow ("Mid / high crossover", ids::kMidHighId, " Hz", 0, "Where the middle and the high absorption band meet.");
    addSettingsRow ({}, absorptionPanel, AbsorptionPanel::kHeight);
}

void ViMiCAudioProcessorEditor::addRoomDial (const juce::String& caption, const juce::String& parameterId, const juce::String& tooltip)
{
    auto slider = std::make_unique<juce::Slider>();
    slider->setTooltip (tooltip);
    slider->setTitle ("Room " + caption.toLowerCase());
    auto* parameter = vimicProcessor.getValueTreeState().getParameter (parameterId);
    jassert (parameter != nullptr);
    sliderAttachments.push_back (std::make_unique<juce::SliderParameterAttachment> (*parameter, *slider, nullptr));
    slider->textFromValueFunction = [] (double v) { return juce::String (v, 1) + " m"; };
    slider->valueFromTextFunction = [] (const juce::String& text) { return text.getDoubleValue(); };
    slider->updateText();
    addPanningDial (caption, *slider);

    sliderIds.push_back (parameterId);
    sliders.push_back (std::move (slider));
}

void ViMiCAudioProcessorEditor::addSliderRow (const juce::String& caption, const juce::String& parameterId, const juce::String& suffix, int decimals, const juce::String& tooltip)
{
    auto slider = std::make_unique<juce::Slider>();
    slider->setSliderStyle (juce::Slider::LinearHorizontal);
    slider->setTextBoxStyle (juce::Slider::TextBoxRight, false, 64, 22);
    slider->setTooltip (tooltip);
    addSettingsRow (caption, *slider);

    auto* parameter = vimicProcessor.getValueTreeState().getParameter (parameterId);
    jassert (parameter != nullptr);
    sliderAttachments.push_back (std::make_unique<juce::SliderParameterAttachment> (*parameter, *slider, nullptr));

    // After the attachment, which installs its own text functions: the unit and the decimals.
    slider->textFromValueFunction = [suffix, decimals] (double v)
    {
        const double shown = std::abs (v) < 0.5 * std::pow (10.0, -decimals) ? 0.0 : v;   // no "-0.0"
        return juce::String (shown, decimals) + suffix;
    };
    slider->valueFromTextFunction = [] (const juce::String& text) { return text.getDoubleValue(); };
    slider->updateText();

    sliderIds.push_back (parameterId);
    sliders.push_back (std::move (slider));
}

void ViMiCAudioProcessorEditor::updateFadeSliders()
{
    const bool fades = vimic::params::isCrossFade (vimicProcessor.getDelayMode());
    for (const auto& id : { vimic::params::kFadeThresholdId, vimic::params::kFadeTimeId })
        if (auto* slider = getSlider (id))
            slider->setEnabled (fades);

    // Only the setting of the chosen distance law does anything.
    const bool inverse = lawBox.getSelectedId() != 2;
    if (auto* slider = getSlider (vimic::params::kDistancePowerId))
        slider->setEnabled (inverse);
    if (auto* slider = getSlider (vimic::params::kDistanceDbId))
        slider->setEnabled (! inverse);

    // The two delay switches follow the menu (which follows the parameter).
    const int mode = std::max (delayBox.getSelectedId(), 1) - 1;
    const juce::ScopedValueSetter<bool> guard (syncingDelay, true);
    delayReference.setSelectedId (mode >= 2 ? 2 : 1, juce::dontSendNotification);
    delayChange.setSelectedId ((mode & 1) != 0 ? 2 : 1, juce::dontSendNotification);
}

juce::Slider* ViMiCAudioProcessorEditor::getSlider (const juce::String& parameterId) noexcept
{
    for (size_t i = 0; i < sliderIds.size(); ++i)
        if (sliderIds[i] == parameterId)
            return sliders[i].get();

    return nullptr;
}
