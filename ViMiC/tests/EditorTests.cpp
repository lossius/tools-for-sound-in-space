// SPDX-FileCopyrightText: 2026 Trond Lossius
// SPDX-License-Identifier: AGPL-3.0-or-later

/** @file EditorTests.cpp
    @brief Editor tests for ViMiC: the shared controls are present or hidden as intended, the settings follow the parameters, the tables have the
    yaw and pattern columns and the word "Microphone", the pickup lobes; optional PNG snapshot (pass an output path as argv[1]). */

#include "../../shared/tests/HelpChecks.h"
#include "../Source/PluginEditor.h"
#include "../Source/ViMiCParameters.h"
#include "vimic/Absorption.h"
#include "../Source/PluginProcessor.h"
#include "tlos/Parameters.h"

#include <cmath>
#include <cstdio>
#include <iostream>
#include <numbers>

/** Number of failed checks so far; the exit code of main(). */
static int failures = 0;

/** Counts and prints a failed condition, and carries on with the next check. */
#define CHECK(cond)                                                          \
    do {                                                                     \
        if (! (cond)) {                                                      \
            std::printf ("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond);     \
            ++failures;                                                      \
        }                                                                    \
    } while (false)

/** Current real value of a parameter. */
static float value (ViMiCAudioProcessor& p, const juce::String& id)
{
    return p.getValueTreeState().getRawParameterValue (id)->load();
}

/** Sets a parameter to a real value. */
static void setParam (ViMiCAudioProcessor& p, const juce::String& id, float v)
{
    auto* prm = p.getValueTreeState().getParameter (id);
    prm->setValueNotifyingHost (prm->convertTo0to1 (v));
}

/** The area enclosed by a closed path of points (the lobe), by the shoelace formula. */
static double areaOf (const juce::Path& path)
{
    double area = 0.0;
    juce::Point<float> previous;
    bool first = true;
    juce::PathFlatteningIterator it (path);
    while (it.next())
    {
        area += (double) it.x1 * it.y2 - (double) it.x2 * it.y1;
        first = false;
    }
    (void) previous; (void) first;
    return std::abs (area) * 0.5;
}

/** Runs the editor tests; with argv[1] writes a PNG snapshot of the editor there. @return 0 if every check passed. */
int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI juceInit;

    ViMiCAudioProcessor p;
    juce::AudioProcessor::BusesLayout layout;
    layout.inputBuses.add  (juce::AudioChannelSet::discreteChannels (4));
    layout.outputBuses.add (juce::AudioChannelSet::discreteChannels (6));
    CHECK (p.setBusesLayout (layout));
    p.setPlayConfigDetails (4, 6, 48000.0, 512);
    p.prepareToPlay (48000.0, 512);

    std::unique_ptr<ViMiCAudioProcessorEditor> editor (static_cast<ViMiCAudioProcessorEditor*> (p.createEditor()));
    CHECK (editor != nullptr);
    editor->setSize (tlos::SpatialEditor::kBaseWidth, tlos::SpatialEditor::kBaseHeight);
    editor->syncControls();

    // The shared controls are there, the overlay toggle is for the microphone patterns, and the outputs are called microphones.
    CHECK (editor->createShowMenu().getNumItems() == 4);                  // microphone patterns (on), links and two kinds of levels
    CHECK (editor->getField().getShowOverlay());
    CHECK (editor->getSettingsButton().isVisible());   // (the reset button is in the last settings tab)
    CHECK (editor->getSourceCountBox().getSelectedId() == 4 && editor->getSpeakerCountBox().getSelectedId() == 6);

    // The settings window: ViMiC's rows, no outside rolloff, polar coordinates.
    {
        auto& window = editor->showSettingsWindow();
        CHECK (window.isVisible() && window.getName() == "ViMiC - Settings");
        CHECK (! editor->getOutsideSlider().isVisible() && ! editor->getVirtualModeBox().isVisible());
        CHECK (editor->getCoordinateSwitch().getSelectedId() == 1);                 // Cartesian, as in the other plugins
        CHECK (editor->getRoomSlider().getTitle() == "Pad size");                                  // the room of the reflections is in the settings

        auto& content = editor->getSettingsContent();

        // The settings are in tabs, one for each theme, and the window is as tall as the tallest one: no scrolling, and far shorter than the old single column.
        CHECK (content.getTabCount() == 3 && content.getTabTitle (0) == "Sound" && content.getTabTitle (1) == "Room" && content.getTabTitle (2) == "Layout and OSC");
        CHECK (content.getActiveTab() == 0 && content.getPreferredHeight() < 700);
        {
            // Whether it scrolls depends on the screen (the displays of the CI runners are low): it must, exactly when the content is taller than what fits.
            int fits = 100000;
            if (const auto* display = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
                fits = std::max (300, juce::roundToInt (display->userBounds.getHeight()) - 110);
            CHECK (window.isScrolling() == (content.getPreferredHeight() > fits));
        }
        CHECK (content.tabOf (&editor->getDistanceLawBox()) == 0 && content.tabOf (&editor->getDelayReferenceSwitch()) == 0 && content.tabOf (&editor->getDelayChangeSwitch()) == 0
               && content.tabOf (&editor->getDelayModeBox()) < 0 && content.tabOf (&editor->getAbsorptionPanel()) == 1
               && content.tabOf (&editor->getReflectionBox()) < 0 && content.tabOf (&editor->getResetButton()) == 2 && content.tabOf (&content.getOscPanel()) == 2);
        CHECK (content.tabOf (editor->getSlider (vimic::params::kTemperatureId)) == 0 && content.tabOf (editor->getSlider (vimic::params::kRoomWidthId)) < 0
               && content.tabOf (editor->getSlider (vimic::params::kDirectGainId)) == 0 && content.tabOf (editor->getSlider (vimic::params::kMidHighId)) == 1
               && content.tabOf (editor->getSlider (vimic::params::kRefl1GainId)) == 1);

        // Only the controls of the tab that shows are visible; a click on a tab button (setActiveTab) changes that.
        const auto show = [&] (juce::Component& c) { content.setActiveTab (content.tabOf (&c)); };
        show (editor->getResetButton());
        CHECK (editor->getResetButton().isVisible() && ! editor->getDistanceLawBox().isVisible() && ! editor->getAbsorptionPanel().isVisible());
        show (editor->getDistanceLawBox());
        CHECK (editor->getDistanceLawBox().isVisible() && ! editor->getResetButton().isVisible() && content.getActiveTab() == 0);
        content.setActiveTab (99);                                                                  // limited to the last tab
        CHECK (content.getActiveTab() == 2 && content.getOscPanel().isVisible() && editor->getResetButton().isVisible());
        show (editor->getDistanceLawBox());

        CHECK (editor->getDistanceLawBox().isVisible() && editor->getDistanceLawBox().getParentComponent() == &content);
        show (editor->getDelayReferenceSwitch());
        CHECK (editor->getDelayReferenceSwitch().isVisible() && editor->getDelayChangeSwitch().isVisible() && ! editor->getDelayModeBox().isVisible());
        for (const auto& id : { vimic::params::kDistancePowerId, vimic::params::kDistanceDbId, vimic::params::kMinDistanceId,
                                vimic::params::kTemperatureId,
                                vimic::params::kDirectGainId, vimic::params::kOutputGainId })
        {
            auto* slider = editor->getSlider (id);
            if (slider != nullptr)
                show (*slider);
            CHECK (slider != nullptr && slider->isVisible() && slider->getWidth() > 50 && slider->getParentComponent() == &content);
            if (slider != nullptr)
                CHECK (std::abs (slider->getValue() - (double) value (p, id)) < 1e-3);                   // shows the parameter
        }

        // The delay modes are one menu of four; the fade settings are only enabled in the cross-fade modes.
        CHECK (editor->getDelayModeBox().getNumItems() == 4 && editor->getDelayModeBox().getSelectedId() == 1
               && editor->getDelayReferenceSwitch().getSelectedId() == 1 && editor->getDelayChangeSwitch().getSelectedId() == 1);

        // The distance law enables one of its two settings.
        {
            auto* exponent = editor->getSlider (vimic::params::kDistancePowerId);
            auto* perMetre = editor->getSlider (vimic::params::kDistanceDbId);
            editor->updateFadeSliders();
            CHECK (exponent->isEnabled() && ! perMetre->isEnabled());
            editor->getDistanceLawBox().setSelectedId (2, juce::sendNotificationSync);
            CHECK (! exponent->isEnabled() && perMetre->isEnabled());
            editor->getDistanceLawBox().setSelectedId (1, juce::sendNotificationSync);
            CHECK (exponent->isEnabled() && ! perMetre->isEnabled());
        }

        // The two switches are the four modes: Relative / Absolute and Smooth / Cross-fade (the menu is the parameter's control).
        editor->getDelayReferenceSwitch().setSelectedId (2, juce::sendNotificationSync);
        CHECK (p.getDelayMode() == vimic::params::DelayMode::AbsoluteDoppler);
        editor->getDelayChangeSwitch().setSelectedId (2, juce::sendNotificationSync);
        CHECK (p.getDelayMode() == vimic::params::DelayMode::AbsoluteCrossFade && editor->getDelayModeBox().getSelectedId() == 4);
        editor->getDelayReferenceSwitch().setSelectedId (1, juce::sendNotificationSync);
        CHECK (p.getDelayMode() == vimic::params::DelayMode::RelativeCrossFade);
        editor->getDelayChangeSwitch().setSelectedId (1, juce::sendNotificationSync);
        CHECK (p.getDelayMode() == vimic::params::DelayMode::RelativeSmooth);
        for (const auto& id : { vimic::params::kFadeThresholdId, vimic::params::kFadeTimeId })
        {
            auto* slider = editor->getSlider (id);
            if (slider != nullptr)
                show (*slider);
            CHECK (slider != nullptr && slider->isVisible() && slider->getWidth() > 50 && std::abs (slider->getValue() - (double) value (p, id)) < 0.01);
            CHECK (slider != nullptr && ! slider->isEnabled());
        }
        editor->getDelayModeBox().setSelectedId (4, juce::sendNotificationSync);
        CHECK (p.getDelayMode() == vimic::params::DelayMode::AbsoluteCrossFade);
        CHECK (editor->getSlider (vimic::params::kFadeTimeId)->isEnabled() && editor->getSlider (vimic::params::kFadeThresholdId)->isEnabled());
        setParam (p, vimic::params::kDelayModeId, 2.0f);                // a host change: Absolute, Doppler
        editor->updateFadeSliders();                                    // (a timer does this in a host)
        CHECK (editor->getDelayModeBox().getSelectedId() == 3 && ! editor->getSlider (vimic::params::kFadeTimeId)->isEnabled()
               && editor->getDelayReferenceSwitch().getSelectedId() == 2 && editor->getDelayChangeSwitch().getSelectedId() == 1);
        setParam (p, vimic::params::kDelayModeId, 1.0f);                // Relative, cross-fade
        editor->updateFadeSliders();
        CHECK (editor->getSlider (vimic::params::kFadeTimeId)->isEnabled());
        setParam (p, vimic::params::kDelayModeId, 0.0f);
        editor->getSlider (vimic::params::kFadeTimeId)->setValue (120.0, juce::sendNotificationSync);
        CHECK (std::abs (value (p, vimic::params::kFadeTimeId) - 120.0f) < 0.5f);
        setParam (p, vimic::params::kFadeTimeId, 50.0f);

        // The room, the reflections and the walls.
        for (const auto& id : { vimic::params::kRefl1GainId, vimic::params::kRefl2GainId,
                                vimic::params::kThresholdId, vimic::params::kAirCutoffId, vimic::params::kLowMidId, vimic::params::kMidHighId })
        {
            auto* slider = editor->getSlider (id);
            if (slider != nullptr)
                show (*slider);
            CHECK (slider != nullptr && slider->isVisible() && slider->getWidth() > 50 && slider->getParentComponent() == &content);
            if (slider != nullptr)
                CHECK (std::abs (slider->getValue() - (double) value (p, id)) < 1e-2 * std::max (1.0, std::abs ((double) value (p, id))));
        }
        // The reflection order and the size of the room are in the main window (the Panning card, under "Room"), not in the tabs.
        for (const auto& id : { vimic::params::kRoomWidthId, vimic::params::kRoomDepthId, vimic::params::kRoomHeightId })
            CHECK (editor->getSlider (id) != nullptr && editor->getSlider (id)->getParentComponent() != nullptr && editor->getSlider (id)->isShowing() == editor->isShowing());
        CHECK (editor->getReflectionBox().isVisible() && editor->getReflectionBox().getSelectedId() == 1);                       // Off
        editor->getReflectionBox().setSelectedId (3, juce::sendNotificationSync);
        CHECK (p.getRoomSettings().order == 2);
        setParam (p, vimic::params::kReflOrderId, 1.0f);
        CHECK (editor->getReflectionBox().getSelectedId() == 2);
        CHECK (editor->getSlider (vimic::params::kThresholdId)->getTextFromValue (vimic::params::kThresholdOff) == "off");
        editor->getSlider (vimic::params::kRoomWidthId)->setValue (14.0, juce::sendNotificationSync);
        CHECK (std::abs (p.getRoomSettings().room.width - 14.0) < 1e-3);

        // The absorption panel: sliders attached to the parameters; a preset writes three parameters; any other values show "custom".
        auto& panel = editor->getAbsorptionPanel();
        show (panel);
        CHECK (panel.isVisible() && panel.getParentComponent() == &content && panel.getHeight() == AbsorptionPanel::kHeight && panel.getWidth() >= 400);
        CHECK (std::abs (panel.getSlider (vimic::Floor, 2).getValue() - 8.0) < 0.05);
        panel.getSlider (vimic::Left, 0).setValue (33.0, juce::sendNotificationSync);
        CHECK (std::abs (value (p, vimic::params::absorptionId (vimic::Left, 0)) - 33.0f) < 0.05f);
        panel.refresh();
        CHECK (panel.getPresetBox (vimic::Left).getSelectedId() == 1 && panel.getPresetBox (vimic::Right).getSelectedId() > 1);   // custom; drywall
        const auto* carpet = vimic::findSurfacePreset ("carpet");
        int carpetId = 0;
        for (int id = 2; id < 2 + (int) vimic::surfacePresets().size(); ++id)
            if (panel.getPresetBox (vimic::Left).getItemText (panel.getPresetBox (vimic::Left).indexOfItemId (id)) == "carpet")
                carpetId = id;
        CHECK (carpet != nullptr && carpetId > 0);
        panel.getPresetBox (vimic::Rear).setSelectedId (carpetId, juce::sendNotificationSync);
        CHECK (std::abs (value (p, vimic::params::absorptionId (vimic::Rear, 0)) - 6.0f) < 0.05f && std::abs (value (p, vimic::params::absorptionId (vimic::Rear, 2)) - 63.0f) < 0.05f);
        CHECK (std::abs (panel.getSlider (vimic::Rear, 1).getValue() - 37.0) < 0.05);                                  // the slider follows
        panel.getAllBox().setSelectedId (carpetId, juce::sendNotificationSync);                                        // all walls
        for (int wall = 0; wall < vimic::WallCount; ++wall)
            CHECK (std::abs (value (p, vimic::params::absorptionId (wall, 1)) - 37.0f) < 0.05f && panel.getPresetBox (wall).getSelectedId() == carpetId);
        for (int wall = 0; wall < vimic::WallCount; ++wall)
            panel.applyPreset (wall, *vimic::findSurfacePreset (wall < 4 ? "drywall" : wall == 4 ? "wood" : "plaster"));    // the defaults again
        setParam (p, vimic::params::kRoomWidthId, 10.0f);
        setParam (p, vimic::params::kReflOrderId, 0.0f);

        // The controls write to the parameters, and a host change moves them.
        editor->getSlider (vimic::params::kTemperatureId)->setValue (5.0, juce::sendNotificationSync);
        CHECK (std::abs (value (p, vimic::params::kTemperatureId) - 5.0f) < 1e-3f);
        editor->getDistanceLawBox().setSelectedId (2, juce::sendNotificationSync);
        CHECK (value (p, vimic::params::kDistanceLawId) > 0.5f);
        setParam (p, vimic::params::kDistanceLawId, 0.0f);
        CHECK (editor->getDistanceLawBox().getSelectedId() == 1);
        editor->getDelayModeBox().setSelectedId (3, juce::sendNotificationSync);
        CHECK (p.getDelayMode() == vimic::params::DelayMode::AbsoluteDoppler);
        setParam (p, vimic::params::kDelayModeId, 0.0f);
        setParam (p, vimic::params::kTemperatureId, 20.0f);

        if (argc > 1)
            for (int tab = 0; tab < content.getTabCount(); ++tab)
            {
                content.setActiveTab (tab);
                juce::File out (juce::String (argv[1]).replace (".png", "-settings-" + content.getTabTitle (tab).toLowerCase() + ".png"));
                out.deleteFile();
                juce::FileOutputStream stream (out);
                juce::PNGImageFormat png;
                CHECK (stream.openedOk() && png.writeImageToStream (content.createComponentSnapshot (content.getLocalBounds(), true, 1.0f), stream));
                std::printf ("wrote %s\n", out.getFullPathName().toRawUTF8());
            }
        content.setActiveTab (0);
        window.setVisible (false);
    }

    // The tables: yaw and pattern for the microphones, no spread for the sources, and the word "Microphones".
    {
        auto& sources = editor->showTableWindow (tlos::io::Kind::Sources);
        auto& speakers = editor->showTableWindow (tlos::io::Kind::Speakers);
        CHECK (speakers.getName() == "ViMiC - Microphones" && sources.getName() == "ViMiC - Sources");
        CHECK (! speakers.getContent().getVirtualModeBox().isShowing() && ! speakers.getContent().getVirtualModeBox().isVisible());          // no virtual speakers in ViMiC
        CHECK (speakers.getContent().getVirtualTable() == nullptr);
        auto& sourceHeader = sources.getContent().getMainTable().getTable().getHeader();
        auto& micHeader = speakers.getContent().getMainTable().getTable().getHeader();
        CHECK (sourceHeader.getNumColumns (true) == 14 && micHeader.getNumColumns (true) == 16);      // sources: no Spread, but Height, Yaw, Pitch, Pattern and Exponent; microphones: Polarity too
        // A line where the direction and pattern begin, and where the level begins; height belongs to the position.
        for (const auto* header : { &sourceHeader, &micHeader })
        {
            const auto line = [header] (int id) { return (bool) header->getProperties()["groupLine" + juce::String (id)]; };
            CHECK (! line (tlos::PositionTable::extraColumn) && line (tlos::PositionTable::extraColumn + 1)
                   && ! line (tlos::PositionTable::extraColumn + 2) && line (tlos::PositionTable::trimColumn));
        }
        CHECK (sourceHeader.getColumnName (tlos::PositionTable::extraColumn).startsWith ("Height") && sourceHeader.getColumnName (tlos::PositionTable::extraColumn + 1).startsWith ("Yaw")
           && sourceHeader.getColumnName (tlos::PositionTable::extraColumn + 2).startsWith ("Pitch") && sourceHeader.getColumnName (tlos::PositionTable::extraColumn + 3) == "Pattern");
        CHECK (micHeader.getColumnName (tlos::PositionTable::extraColumn).startsWith ("Height") && micHeader.getColumnName (tlos::PositionTable::extraColumn + 1).startsWith ("Yaw")
           && micHeader.getColumnName (tlos::PositionTable::extraColumn + 2).startsWith ("Pitch") && micHeader.getColumnName (tlos::PositionTable::extraColumn + 3) == "Pattern");

        auto& table = speakers.getContent().getMainTable();
        p.setSpeakersEditable (true);
        speakers.getContent().refresh();
        CHECK (table.setValueFromText (1, tlos::PositionTable::extraColumn + 1, "45") == "45.0" && std::abs (value (p, vimic::params::micYawId (1)) - 45.0f) < 1e-3f);
        CHECK (table.setValueFromText (1, tlos::PositionTable::extraColumn + 1, "500") == "140.0");                                    // an angle wraps round (500 = 140)
        setParam (p, vimic::params::micYawId (1), 0.0f);

        // Scrubbing: a drag up or down on a cell changes the value by a fixed step per pixel (a 200th of the range for a column of the plugin), in one change gesture.
        {
            const int yaw = tlos::PositionTable::extraColumn + 1, pitch = tlos::PositionTable::extraColumn + 2, pattern = tlos::PositionTable::extraColumn + 3;
            CHECK (std::abs (table.getScrubStep (yaw) - 1.8) < 1e-9 && std::abs (table.getScrubStep (tlos::PositionTable::xColumn) - 0.05) < 1e-9
                   && std::abs (table.getScrubStep (tlos::PositionTable::trimColumn) - 0.1) < 1e-9);
            struct Counter final : juce::AudioProcessorParameter::Listener
            {
                int begins = 0, ends = 0, changes = 0;
                void parameterValueChanged (int, float) override { ++changes; }
                void parameterGestureChanged (int, bool starting) override { (starting ? begins : ends)++; }
            } counter;
            auto* yawParameter = p.getValueTreeState().getParameter (vimic::params::micYawId (1));
            yawParameter->addListener (&counter);
            table.beginScrub (1, yaw);
            table.scrubTo (10.0);
            CHECK (std::abs (value (p, vimic::params::micYawId (1)) - 18.0f) < 0.01f);
            table.scrubTo (-10.0);
            CHECK (std::abs (value (p, vimic::params::micYawId (1)) + 18.0f) < 0.01f);
            table.scrubTo (120.0);                                                     // 216 degrees wraps round to -144
            CHECK (std::abs (value (p, vimic::params::micYawId (1)) + 144.0f) < 0.01f);
            table.endScrub();
            yawParameter->removeListener (&counter);
            CHECK (counter.begins == 1 && counter.ends == 1 && counter.changes >= 3);
            setParam (p, vimic::params::micYawId (1), 0.0f);

            // The pitch is limited to its range, not wrapped.
            table.beginScrub (1, pitch);
            table.scrubTo (1000.0);
            table.endScrub();
            CHECK (std::abs (value (p, vimic::params::micPitchId (1)) - 90.0f) < 0.01f);
            setParam (p, vimic::params::micPitchId (1), 0.0f);

            // Dials: the yaw is a direction, the pitch an elevation, the pattern has none but a menu of named values.
            double degrees = 0.0;
            setParam (p, vimic::params::micYawId (1), 30.0f);
            CHECK (table.dialOf (1, yaw, degrees) == 1 && std::abs (degrees - 30.0) < 1e-3 && table.dialOf (1, pitch, degrees) == 2 && table.dialOf (1, pattern, degrees) == 0);
            CHECK (table.dialOf (1, tlos::PositionTable::xColumn, degrees) == 0);       // x, y: no dial, until the table is in polar mode
            setParam (p, vimic::params::micYawId (1), 0.0f);
            const auto presets = table.getPresets (pattern);
            CHECK (presets.size() == 6 && presets.front().name == "Omni" && presets.back().name == "Figure-8" && table.getPresets (yaw).empty());
            table.setPreset (1, pattern, presets[3].value);                            // supercardioid
            CHECK (std::abs ((double) value (p, vimic::params::micPatternId (1)) - presets[3].value) < 1e-3);
            setParam (p, vimic::params::micPatternId (1), 0.5f);

            // In polar mode the azimuth has a dial too, and a drag on it turns the position round the listener at the same distance.
            p.setCoordinateMode (tlos::SpatialProcessor::CoordinateMode::Polar);
            const double before = std::hypot ((double) value (p, tlos::params::speakerId (1, 'x')), (double) value (p, tlos::params::speakerId (1, 'y')));
            const double azimuth = table.getValue (1, tlos::PositionTable::xColumn);
            CHECK (table.dialOf (1, tlos::PositionTable::xColumn, degrees) == 1 && std::abs (degrees - azimuth) < 1e-6 && table.dialOf (1, tlos::PositionTable::yColumn, degrees) == 0);
            table.beginScrub (1, tlos::PositionTable::xColumn);
            table.scrubTo (10.0);
            table.endScrub();
            CHECK (std::abs (std::hypot ((double) value (p, tlos::params::speakerId (1, 'x')), (double) value (p, tlos::params::speakerId (1, 'y'))) - before) < 1e-3
                   && std::abs (juce::jmap (table.getValue (1, tlos::PositionTable::xColumn) - azimuth, -180.0, 180.0, -180.0, 180.0) - 10.0) < 0.01);
            p.setCoordinateMode (tlos::SpatialProcessor::CoordinateMode::Cartesian);

            // The table's Edit / View switch is the same setting as in the main window; in View the table is locked.
            auto& edit = speakers.getContent().getEditSwitch();
            CHECK (edit.getRight() <= speakers.getContent().getCoordinateSwitch().getX());
            edit.setSelectedId (2);
            CHECK (! p.canEditSpeakers());
            const float kept = value (p, vimic::params::micPatternId (1));
            table.setValueFromText (1, tlos::PositionTable::extraColumn + 3, "0.9");
            table.beginScrub (1, tlos::PositionTable::trimColumn);
            table.scrubTo (50.0);
            table.endScrub();
            CHECK (juce::exactlyEqual (value (p, vimic::params::micPatternId (1)), kept) && std::abs (value (p, tlos::params::speakerTrimId (1))) < 1e-4f);
            edit.setSelectedId (1);
            CHECK (p.canEditSpeakers());
            CHECK (! p.getPatternOutline (true, 1).isEmpty());
        }
        CHECK (table.setValueFromText (1, tlos::PositionTable::extraColumn + 3, "0.3") == "0.30" && std::abs (value (p, vimic::params::micPatternId (1)) - 0.3f) < 1e-4f);
        CHECK (table.setValueFromText (1, tlos::PositionTable::extraColumn + 3, "7") == "1.00");                                   // limited to 0..1
        CHECK (table.setValueFromText (1, tlos::PositionTable::extraColumn + 3, "much") == "1.00");                                // rubbish is rejected
        setParam (p, vimic::params::micYawId (1), 0.0f);
        setParam (p, vimic::params::micPatternId (1), 0.5f);

        // The sources table has them as well.
        auto& sourceTable = sources.getContent().getMainTable();
        CHECK (sourceTable.getValue (0, tlos::PositionTable::extraColumn + 3) == 1.0 && sourceTable.getValue (0, tlos::PositionTable::extraColumn) == 1.5);                                                 // a source is omni by default
        CHECK (sourceTable.setValueFromText (0, tlos::PositionTable::extraColumn + 1, "-60") == "-60.0" && std::abs (value (p, vimic::params::srcYawId (0)) + 60.0f) < 1e-3f);
        CHECK (sourceTable.setValueFromText (0, tlos::PositionTable::extraColumn + 3, "0.5") == "0.50" && std::abs (value (p, vimic::params::srcPatternId (0)) - 0.5f) < 1e-4f);
        CHECK (sourceTable.setValueFromText (0, tlos::PositionTable::extraColumn + 3, "9") == "1.00");
        CHECK (sourceTable.setValueFromText (0, tlos::PositionTable::extraColumn, "4.5") == "4.50" && std::abs (value (p, vimic::params::srcHeightId (0)) - 4.5f) < 1e-3f);
        CHECK (sourceTable.setValueFromText (0, tlos::PositionTable::extraColumn + 2, "120") == "90.0");                           // pitch is limited to +-90
        CHECK (table.setValueFromText (1, tlos::PositionTable::extraColumn + 2, "-30") == "-30.0" && std::abs (value (p, vimic::params::micPitchId (1)) + 30.0f) < 1e-3f);
        CHECK (table.setValueFromText (1, tlos::PositionTable::extraColumn, "-2") == "0.00");                                      // the floor is the lowest height
        setParam (p, vimic::params::srcHeightId (0), 1.5f);
        setParam (p, vimic::params::srcPitchId (0), 0.0f);
        setParam (p, vimic::params::micPitchId (1), 0.0f);
        setParam (p, vimic::params::micHeightId (1), 1.5f);
        setParam (p, vimic::params::srcYawId (0), 0.0f);
        setParam (p, vimic::params::srcPatternId (0), 1.0f);
    }

    // The spread has no use: a spread drag (Option) on a source does nothing, and its circle is never drawn.
    auto& field = editor->getField();
    field.refresh();
    const auto start = field.toView ((double) value (p, tlos::params::sourceId (0, 'x')), (double) value (p, tlos::params::sourceId (0, 'y')));
    juce::ModifierKeys option (juce::ModifierKeys::altModifier);
    field.pressAt (start, option);
    field.dragTo (start + juce::Point<float> (0.0f, -60.0f));
    field.release();
    CHECK (value (p, tlos::params::spreadId (0)) < 1e-6f);

    // The Selection card of a microphone has its polarity, and dragging the picture turns it. The pattern field changes the pattern.
    {
        auto& panel = editor->getSelectionPanel();
        p.setSpeakersEditable (true);
        field.setSpeakerSelection ({ 0 });
        editor->syncControls();
        auto* polarity = panel.findField ("Polarity");
        CHECK (polarity != nullptr && polarity->getValueText() == "Restricted" && polarity->onMenu);
        polarity->onTyped ("0");
        editor->syncControls();
        CHECK (polarity->getValueText() == "Bipolar" && value (p, vimic::params::micPolarityId (0)) < 0.5f);
        polarity->onTyped ("1");
        CHECK (panel.findField ("Exponent") != nullptr && panel.findField ("Exponent")->getValueText() == "1.00");

        // A quarter turn round the picture, from its right side to its top, adds 90 degrees of yaw.
        setParam (p, vimic::params::micYawId (0), 0.0f);
        editor->syncControls();
        const auto picture = panel.getPictureArea().toFloat();
        CHECK (picture.getWidth() > 150.0f && picture.getHeight() > 100.0f);
        const auto source = juce::Desktop::getInstance().getMainMouseSource();
        const auto event = [&] (juce::Point<float> at)
        {
            return juce::MouseEvent (source, at, juce::ModifierKeys::leftButtonModifier, 0.5f, 0.0f, 0.0f, 0.0f, 0.0f, &panel, &panel, juce::Time(), at, juce::Time(), 1, true);
        };
        panel.mouseDown (event (picture.getCentre().translated (40.0f, 0.0f)));
        panel.mouseDrag (event (picture.getCentre().translated (0.0f, -40.0f)));
        panel.mouseUp (event (picture.getCentre().translated (0.0f, -40.0f)));
        CHECK (std::abs (value (p, vimic::params::micYawId (0)) - 90.0f) < 0.5f);
        setParam (p, vimic::params::micYawId (0), 0.0f);
        editor->syncControls();

        auto* pattern = panel.findField ("Pattern");
        CHECK (pattern != nullptr);
        CHECK (pattern->onMenu && pattern->getTitleSuffix() == "Cardioid");                       // 0.5 is named
        pattern->onTyped ("0.33");
        editor->syncControls();
        CHECK (pattern->getTitleSuffix() == "Supercardioid" && std::abs (value (p, vimic::params::micPatternId (0)) - 0.33f) < 1e-3f);
        pattern->onTyped ("0.4");
        editor->syncControls();
        CHECK (pattern->getTitleSuffix().isEmpty());                                              // a free value has no name
        pattern->onTyped ("0");
        editor->syncControls();
        CHECK (pattern->getTitleSuffix() == "Figure-8");
        CHECK (std::abs (value (p, vimic::params::micPatternId (0))) < 1e-3f);
        setParam (p, vimic::params::micPatternId (0), 0.5f);
        field.setSelection ({ 0 });
        editor->syncControls();
        CHECK (panel.findField ("Polarity") == nullptr);          // a source has none

        // Microphones on View: the card still shows them, but nothing can be changed.
        p.setSpeakersEditable (false);
        field.setSpeakerSelection ({ 0 });
        editor->syncControls();
        CHECK (panel.isReadOnly() && panel.hasPicture() && ! panel.findField ("Pattern")->isEnabled() && ! panel.findField ("Polarity")->isEnabled());
        panel.findField ("Pattern")->onTyped ("0.1");
        CHECK (std::abs (value (p, vimic::params::micPatternId (0)) - 0.5f) < 1e-3f);

        // The picture shows what the members share: it goes away when their orientations differ.
        setParam (p, vimic::params::micYawId (1), value (p, vimic::params::micYawId (0)) + 45.0f);
        field.setSpeakerSelection ({ 0, 1 });
        editor->syncControls();
        CHECK (! panel.hasPicture());
        field.clearSelection();
        setParam (p, vimic::params::micYawId (1), 0.0f);

        // Cmd+Shift drag turns a single microphone on Edit (and selects it); on View it does not.
        setParam (p, vimic::params::micYawId (0), 0.0f);
        const juce::ModifierKeys turn (juce::ModifierKeys::commandModifier | juce::ModifierKeys::shiftModifier);
        for (const bool editable : { false, true })
        {
            p.setSpeakersEditable (editable);
            field.clearSelection();
            field.refresh();
            const auto grab = field.toView ((double) value (p, tlos::params::speakerId (0, 'x')), (double) value (p, tlos::params::speakerId (0, 'y')));
            field.pressAt (grab, turn);
            field.dragTo (grab - juce::Point<float> (0.0f, 30.0f));
            field.release();
            CHECK (std::abs (value (p, vimic::params::micYawId (0)) - (editable ? 30.0f : 0.0f)) < 0.5f);
        }
        CHECK (field.selectionHoldsSpeakers() && field.getSelection() == std::vector<int> { 0 });
        setParam (p, vimic::params::micYawId (0), 0.0f);
        field.clearSelection();
        p.setSpeakersEditable (false);
    }

    // Rotating a group of microphones (Cmd+Shift, up = counter-clockwise) turns their yaw by the same angle, so a multi-microphone setup keeps its shape and its directions.
    {
        p.setSpeakersEditable (true);
        setParam (p, tlos::params::speakerId (0, 'x'), -1.0f);  setParam (p, tlos::params::speakerId (0, 'y'), 2.0f);
        setParam (p, tlos::params::speakerId (1, 'x'), 1.0f);   setParam (p, tlos::params::speakerId (1, 'y'), 2.0f);
        setParam (p, vimic::params::micYawId (0), 20.0f);
        setParam (p, vimic::params::micYawId (1), 170.0f);                          // turns past 180 degrees: wraps to -170 + ...
        field.refresh();
        const auto mic = [&] (int i) { return field.toView ((double) value (p, tlos::params::speakerId (i, 'x')), (double) value (p, tlos::params::speakerId (i, 'y'))); };
        field.pressAt (mic (0), {});
        field.release();
        field.pressAt (mic (1), juce::ModifierKeys (juce::ModifierKeys::shiftModifier));
        field.release();
        CHECK (field.groupSelection() && p.getSpeakerGroups().groupOf (0) == p.getSpeakerGroups().groupOf (1) && p.getSpeakerGroups().groupOf (0) > 0);
        const auto grab = mic (0);
        field.pressAt (grab, juce::ModifierKeys (juce::ModifierKeys::commandModifier | juce::ModifierKeys::shiftModifier));
        field.dragTo (grab - juce::Point<float> (0.0f, 30.0f));                    // 30 pixels up: 30 degrees counter-clockwise
        field.release();
        const auto wrapped = [] (double d) { while (d > 180.0) d -= 360.0; while (d < -180.0) d += 360.0; return d; };
        CHECK (std::abs (wrapped ((double) value (p, vimic::params::micYawId (0)) - 50.0)) < 0.5);
        CHECK (std::abs (wrapped ((double) value (p, vimic::params::micYawId (1)) - 200.0)) < 0.5);
        CHECK (std::abs (std::hypot (value (p, tlos::params::speakerId (1, 'x')) - value (p, tlos::params::speakerId (0, 'x')),
                                     value (p, tlos::params::speakerId (1, 'y')) - value (p, tlos::params::speakerId (0, 'y'))) - 2.0) < 0.05);   // the distance is kept
        field.ungroupSelection();
        field.clearSelection();
        p.setSpeakersEditable (false);
        setParam (p, vimic::params::micYawId (0), 0.0f);
        setParam (p, vimic::params::micYawId (1), 0.0f);
    }

    // A source with a pattern gets a lobe and an arrow on the pad; paint the pad with one (no crash), and the links follow the source's direction.
    setParam (p, vimic::params::srcPatternId (1), 0.3f);
    setParam (p, vimic::params::srcYawId (1), 40.0f);
    field.refresh();
    {
        juce::Image image (juce::Image::ARGB, editor->getWidth(), editor->getHeight(), true);
        juce::Graphics g (image);
        editor->paintEntireComponent (g, true);
    }
    setParam (p, vimic::params::srcPatternId (1), 1.0f);
    setParam (p, vimic::params::srcYawId (1), 0.0f);

    // The pad drags a source through the parameters, as in the other plugins, and shows its position in the polar mode.
    field.pressAt (start, juce::ModifierKeys());
    field.dragTo (field.toView (3.0, -4.0));
    field.release();
    CHECK (std::abs (value (p, tlos::params::sourceId (0, 'x')) - 3.0f) < 0.2f && std::abs (value (p, tlos::params::sourceId (0, 'y')) + 4.0f) < 0.2f);
    CHECK (field.positionText ({ true, 0 }).startsWith ("x ") && field.nameOf ({ false, 2 }) == "Microphone 3");
    p.setCoordinateMode (tlos::SpatialProcessor::CoordinateMode::Polar);
    CHECK (field.positionText ({ true, 0 }).startsWith ("azimuth"));
    p.setCoordinateMode (tlos::SpatialProcessor::CoordinateMode::Cartesian);

    // The pickup lobes: the area follows the pattern (omni a circle, cardioid 3/8 of it).
    const double circle = std::numbers::pi * 100.0 * 100.0;
    CHECK (std::abs (areaOf (ViMiCField::lobePath (1.0, 1, true, 100.0f)) / circle - 1.0) < 0.01);
    CHECK (std::abs (areaOf (ViMiCField::lobePath (0.5, 1, true, 100.0f)) / circle - 0.375) < 0.01);          // cardioid: 3/8 of the circle
    CHECK (areaOf (ViMiCField::lobePath (0.0, 1, true, 100.0f)) < areaOf (ViMiCField::lobePath (0.0, 1, false, 100.0f)) * 0.55);   // a restricted figure-8 has half the lobes
    CHECK (areaOf (ViMiCField::lobePath (0.5, 3, true, 100.0f)) < areaOf (ViMiCField::lobePath (0.5, 1, true, 100.0f)));          // a larger exponent is sharper

    // A pattern that points up is brighter than a level one, one that points down darker.
    CHECK (ViMiCField::patternColour (0.8).getPerceivedBrightness() > ViMiCField::patternColour (0.0).getPerceivedBrightness());
    CHECK (ViMiCField::patternColour (-0.8).getPerceivedBrightness() < ViMiCField::patternColour (0.0).getPerceivedBrightness());

    // The pad paints (lobes, links) in both coordinate modes without a problem.
    for (auto mode : { tlos::SpatialProcessor::CoordinateMode::Polar, tlos::SpatialProcessor::CoordinateMode::Cartesian })
    {
        p.setCoordinateMode (mode);
        field.refresh();
        juce::Image image (juce::Image::ARGB, editor->getWidth(), editor->getHeight(), true);
        juce::Graphics g (image);
        editor->paintEntireComponent (g, true);
    }
    p.setCoordinateMode (tlos::SpatialProcessor::CoordinateMode::Cartesian);

    // The room is drawn on the pad while the reflections are on (paints without a problem, in both coordinate modes).
    setParam (p, vimic::params::kReflOrderId, 1.0f);
    setParam (p, vimic::params::kRoomWidthId, 14.0f);
    setParam (p, vimic::params::kRoomDepthId, 9.0f);
    field.refresh();
    for (auto mode : { tlos::SpatialProcessor::CoordinateMode::Polar, tlos::SpatialProcessor::CoordinateMode::Cartesian })
    {
        p.setCoordinateMode (mode);
        field.refresh();
        juce::Image image (juce::Image::ARGB, editor->getWidth(), editor->getHeight(), true);
        juce::Graphics g (image);
        editor->paintEntireComponent (g, true);
    }
    p.setCoordinateMode (tlos::SpatialProcessor::CoordinateMode::Polar);

    // For the picture: two sources with a radiation pattern (a cardioid and a sharper one).
    setParam (p, vimic::params::srcPatternId (1), 0.5f);
    setParam (p, vimic::params::srcYawId (1), 40.0f);
    setParam (p, vimic::params::srcPatternId (2), 0.0f);
    setParam (p, vimic::params::srcYawId (2), -120.0f);

    if (argc > 1)
    {
        field.refresh();
        juce::File out (argv[1]);
        out.deleteFile();
        juce::FileOutputStream stream (out);
        juce::PNGImageFormat png;
        CHECK (stream.openedOk() && png.writeImageToStream (editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f), stream));
        std::printf ("wrote %s\n", out.getFullPathName().toRawUTF8());

        // A microphone set to View, selected, with its pattern in the Selection card: <name>-selection.png.
        setParam (p, vimic::params::micYawId (0), 35.0f);
        setParam (p, vimic::params::micPitchId (1), 45.0f);
        setParam (p, vimic::params::micPitchId (3), -45.0f);
        field.refresh();
        field.setSpeakerSelection ({ 0 });
        editor->syncControls();
        juce::File selectionOut (juce::String (argv[1]).replace (".png", "-selection.png"));
        selectionOut.deleteFile();
        juce::FileOutputStream selectionStream (selectionOut);
        CHECK (selectionStream.openedOk() && png.writeImageToStream (editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f), selectionStream));

        // With Hints on: the field in the pad and a card at a value (<name>-hints.png), and the Settings window with its field (<name>-settings-hints.png).
        p.setShowHints (true);
        editor->syncControls();
        if (auto* exponent = editor->getSelectionPanel().findField ("Exponent"))
            editor->explain (*exponent);
        juce::File hintsOut (juce::String (argv[1]).replace (".png", "-hints.png"));
        hintsOut.deleteFile();
        juce::FileOutputStream hintsStream (hintsOut);
        CHECK (hintsStream.openedOk() && png.writeImageToStream (editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f), hintsStream));
        auto& settings = editor->getSettingsContent();
        p.setShowHints (true, tlos::SpatialProcessor::HintsWindow::Settings);
        settings.refresh();
        settings.setActiveTab (0);
        settings.setSize (settings.getWidth(), settings.getPreferredHeight());
        if (auto* law = editor->getSlider (vimic::params::kDistancePowerId))
            settings.explain (*law);
        juce::File settingsOut (juce::String (argv[1]).replace (".png", "-settings-hints.png"));
        settingsOut.deleteFile();
        juce::FileOutputStream settingsStream (settingsOut);
        CHECK (settingsStream.openedOk() && png.writeImageToStream (settings.createComponentSnapshot (settings.getLocalBounds(), true, 1.0f), settingsStream));
        editor->hideExplanation();
        p.setShowHints (false);
        editor->syncControls();
        field.clearSelection();
        setParam (p, vimic::params::micYawId (0), 0.0f);
        setParam (p, vimic::params::micPitchId (1), 0.0f);
        setParam (p, vimic::params::micPitchId (3), 0.0f);

        // The microphone table in polar mode (dials for the azimuth, the yaw and the pitch, the pattern menu, the global polarity switch): <name>-microphones.png.
        setParam (p, vimic::params::micPitchId (1), 35.0f);
        p.setCoordinateMode (tlos::SpatialProcessor::CoordinateMode::Polar);
        p.setShowHints (true, tlos::SpatialProcessor::HintsWindow::SpeakersTable);
        auto& window = editor->showTableWindow (tlos::io::Kind::Speakers);
        window.getContent().refresh();
        window.getContent().explain (window.getContent().getCoordinateSwitch(), { 10, 10 });
        p.setTestSignal ({ tlos::TestTarget::Kind::Speaker, 1 });
        window.getContent().refresh();
        window.getContent().setBounds (0, 0, window.getWidth(), window.getHeight());
        juce::File tableOut (juce::String (argv[1]).replace (".png", "-microphones.png"));
        tableOut.deleteFile();
        juce::FileOutputStream tableStream (tableOut);
        CHECK (tableStream.openedOk() && png.writeImageToStream (window.getContent().createComponentSnapshot (window.getContent().getLocalBounds(), true, 1.0f), tableStream));
        std::printf ("wrote %s\n", tableOut.getFullPathName().toRawUTF8());
        p.setShowHints (false, tlos::SpatialProcessor::HintsWindow::Settings);
        p.setShowHints (false, tlos::SpatialProcessor::HintsWindow::SpeakersTable);
        window.getContent().refresh();
    }

    // With Hints on, every control of the window explains itself.
    {
        p.setShowHints (true);
        editor->syncControls();
        auto* content = editor->getField().getParentComponent();
        juce::StringArray missing;
        tlos::test::findUnexplained (*content, content, &editor->getField(), missing);
        CHECK (missing.isEmpty());
        if (! missing.isEmpty())
            std::cerr << "Without explanation: " << missing.joinIntoString ("; ") << std::endl;

        // The settings window (the tab buttons name themselves): it has a Hints switch of its own; every setting explains itself in the row at the bottom,
        // sliders mark their default, and the switch moves nothing.
        using Window = tlos::SpatialProcessor::HintsWindow;
        auto& settings = editor->getSettingsContent();
        auto& bar = settings.getHelpBar();
        settings.refresh();
        CHECK (! bar.isOn() && ! p.getShowHints (Window::Settings));   // the main window's switch does not reach it
        const int height = settings.getPreferredHeight();
        const auto switchAt = bar.getButton().getScreenBounds();
        bar.getButton().onClick();
        CHECK (bar.isOn() && p.getShowHints (Window::Settings) && p.getShowHints());
        CHECK (settings.getPreferredHeight() == height && bar.getButton().getScreenBounds() == switchAt);
        for (int tab = 0; tab < settings.getTabCount(); ++tab)
        {
            settings.setActiveTab (tab);
            juce::StringArray unexplained;
            tlos::test::findUnexplained (settings, &settings, nullptr, unexplained);
            CHECK (settings.getTabCount() == 3);
            for (int i = unexplained.size(); --i >= 0;)
                if (unexplained[i].contains ("/ Sound /") || unexplained[i].contains ("/ Room /") || unexplained[i].contains ("/ Layout and OSC /"))   // the tabs
                    unexplained.remove (i);
            CHECK (unexplained.isEmpty());
            if (! unexplained.isEmpty())
                std::cerr << "Settings without explanation: " << unexplained.joinIntoString ("; ") << std::endl;
        }
        settings.setActiveTab (0);
        auto* slider = editor->getSlider (vimic::params::kDistancePowerId);
        CHECK (slider != nullptr && std::abs ((double) slider->getProperties()["defaultValue"] - 1.0) < 1e-6);
        settings.explain (*slider);
        CHECK (bar.getTitle() == "Distance exponent" && bar.getText().isNotEmpty());
        bar.getButton().onClick();
        CHECK (! bar.isOn() && bar.getText().isEmpty() && p.getShowHints());
        settings.explain (*slider);
        CHECK (bar.getText().isEmpty());

        // The table windows have their own switches, and explain controls and columns.
        for (const auto kind : { tlos::io::Kind::Sources, tlos::io::Kind::Speakers })
        {
            auto& content = editor->showTableWindow (kind).getContent();
            auto& row = content.getHelpBar();
            content.refresh();
            CHECK (! row.isOn());
            row.getButton().onClick();
            CHECK (row.isOn() && ! bar.isOn());
            juce::StringArray unexplained;
            tlos::test::findUnexplained (content, &content, &content.getMainTable(), unexplained);
            CHECK (unexplained.isEmpty());
            auto& table = content.getMainTable();
            auto& header = table.getTable().getHeader();
            for (int i = 0; i < header.getNumColumns (true); ++i)
            {
                const auto column = header.getColumnPosition (i);
                content.explain (table, { table.getTable().getX() + column.getCentreX(), table.getTable().getY() + 4 });
                CHECK (row.getText().isNotEmpty() && row.getTitle().isNotEmpty());
            }
            row.getButton().onClick();
            CHECK (! row.isOn() && row.getText().isEmpty());
        }
    }

    editor.reset();

    if (failures == 0)
        std::printf ("All editor tests passed\n");
    return failures == 0 ? 0 : 1;
}
