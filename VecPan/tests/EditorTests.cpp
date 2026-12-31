// SPDX-FileCopyrightText: 2026 Trond Lossius
// SPDX-License-Identifier: AGPL-3.0-or-later

/** @file EditorTests.cpp
    @brief Editor tests for VecPan: the shared controls are present or hidden as intended, the pad drags through the
    parameters, the pad shows the speaker pairs, VBAP links and the polar grid; optional PNG snapshot (pass an output path as argv[1]). */

#include "../../shared/tests/HelpChecks.h"
#include "../Source/PluginEditor.h"
#include "../Source/VecPanParameters.h"
#include "../Source/PluginProcessor.h"
#include "tlos/Parameters.h"

#include <cmath>
#include <cstdio>
#include <iostream>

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
static float value (VecPanAudioProcessor& p, const juce::String& id)
{
    return p.getValueTreeState().getRawParameterValue (id)->load();
}

/** Sets a parameter to a real value. */
static void setParam (VecPanAudioProcessor& p, const juce::String& id, float v)
{
    auto* prm = p.getValueTreeState().getParameter (id);
    prm->setValueNotifyingHost (prm->convertTo0to1 (v));
}

/** Runs the editor tests; with argv[1] writes a PNG snapshot of the editor there. @return 0 if every check passed. */
int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI juceInit;

    VecPanAudioProcessor p;
    juce::AudioProcessor::BusesLayout layout;
    layout.inputBuses.add  (juce::AudioChannelSet::discreteChannels (4));
    layout.outputBuses.add (juce::AudioChannelSet::discreteChannels (6));
    CHECK (p.setBusesLayout (layout));
    p.setPlayConfigDetails (4, 6, 48000.0, 512);
    p.prepareToPlay (48000.0, 512);
    if (p.getSetupName (true) != "Custom" || p.getSetupName (false) != "Custom")
        p.resetLayoutToRings(); // these tests are written for rings, not for the default setup; a restored state is left alone

    std::unique_ptr<VecPanAudioProcessorEditor> editor (static_cast<VecPanAudioProcessorEditor*> (p.createEditor()));
    CHECK (editor != nullptr);
    editor->setSize (tlos::SpatialEditor::kBaseWidth, tlos::SpatialEditor::kBaseHeight);
    editor->syncControls();

    // The overlay toggle (the speaker pairs) is there; there are no virtual speakers.
    CHECK (editor->createShowMenu().getNumItems() == 4);                  // speaker pairs, links and two kinds of levels
    CHECK (editor->getResetButton().isVisible());
    CHECK (editor->getSettingsButton().isVisible() && editor->getSettingsButton().getRight() <= tlos::SpatialEditor::kBaseWidth);

    // The shared controls work: counts, edit modes.
    CHECK (editor->getSourceCountBox().getSelectedId() == 4);
    CHECK (editor->getSpeakerCountBox().getSelectedId() == 6);
    editor->getSpeakersModeSwitch().setSelectedId (1, juce::sendNotificationSync);
    CHECK (p.canEditSpeakers());
    editor->getSpeakersModeSwitch().setSelectedId (2, juce::sendNotificationSync);

    // The settings window has VecPan's centre radius row (under Panning), and starts in polar coordinates.
    {
        auto& window = editor->showSettingsWindow();
        CHECK (window.isVisible() && window.getName() == "VecPan - Settings");
        CHECK (! editor->getVirtualModeBox().isVisible());
        CHECK (editor->getCoordinateSwitch().getSelectedId() == 2);
        auto& centre = editor->getCentreRadiusSlider();
        CHECK (centre.isVisible() && ! editor->getSettingsContent().isParentOf (&centre));
        CHECK (std::abs (centre.getValue() - (double) vecpan::params::kDefaultCentreRadius) < 1e-3);
        centre.setValue (1.5, juce::sendNotificationSync);
        CHECK (std::abs (value (p, vecpan::params::kCentreRadiusId) - 1.5f) < 1e-3f);
        setParam (p, vecpan::params::kCentreRadiusId, 0.5f);                       // a host change moves the slider
        CHECK (std::abs (centre.getValue() - 0.5) < 1e-3);

        // The "Place speakers on circle" button moves the speakers to the farthest one's distance (one step, whatever the Edit/View menu says).
        auto& circle = editor->getCircleButton();
        CHECK (circle.isVisible() && ! editor->getSettingsContent().isParentOf (&circle));
        setParam (p, tlos::params::speakerId (1, 'x'), 3.0f);                      // speaker 2 closer in, speaker 1 stays at 5 m
        setParam (p, tlos::params::speakerId (1, 'y'), 0.0f);
        const auto radius = [&] (int i) { return std::hypot (value (p, tlos::params::speakerId (i, 'x')), value (p, tlos::params::speakerId (i, 'y'))); };
        CHECK (std::abs (radius (1) - 3.0) < 1e-3 && std::abs (radius (0) - 5.0) < 1e-3);
        circle.onClick();
        CHECK (std::abs (radius (1) - radius (0)) < 1e-3 && std::abs (radius (0) - 5.0) < 1e-3 && std::abs (value (p, tlos::params::speakerId (1, 'y'))) < 1e-4f);
        window.setVisible (false);
    }

    // The shared outside rolloff slider is there and writes to its parameter.
    auto& outside = editor->getOutsideSlider();
    outside.setValue (12.0, juce::sendNotificationSync);
    CHECK (std::abs (value (p, tlos::params::kOutsideRolloffId) - 12.0f) < 1e-3f);
    setParam (p, tlos::params::kOutsideRolloffId, 6.0f);

    // The pad drags a source through the parameters, as in the other plugins.
    auto& field = editor->getField();
    field.refresh();
    const auto start = field.toView ((double) value (p, tlos::params::sourceId (0, 'x')), (double) value (p, tlos::params::sourceId (0, 'y')));
    const auto target = field.toView (3.0, -4.0);
    field.pressAt (start, juce::ModifierKeys());
    field.dragTo (target);
    field.release();
    CHECK (std::abs (value (p, tlos::params::sourceId (0, 'x')) - 3.0f) < 0.2f);
    CHECK (std::abs (value (p, tlos::params::sourceId (0, 'y')) + 4.0f) < 0.2f);

    // Where a source is heard: a marker on the reference circle (5 m), with a line from the source, and an arc for a spread.
    {
        auto& pad = static_cast<VecPanField&> (field);
        const auto marker = pad.getPerceivedMarker ({ 1.0, 1.0 }, 0.0);
        CHECK (marker.has_value());
        CHECK (marker && marker->position.getDistanceFrom (pad.toView (5.0 * std::sqrt (0.5), 5.0 * std::sqrt (0.5))) < 1.0f);
        CHECK (marker && marker->strength > 0.99f && marker->arc.size() == 0);
        const auto wide = pad.getPerceivedMarker ({ 1.0, 1.0 }, 1.0);
        CHECK (wide && wide->arc.size() > 2);
        const auto close = pad.getPerceivedMarker ({ 0.0, 0.25 }, 0.0);     // half way into the centre radius
        CHECK (close && std::abs (close->strength - 0.5f) < 0.01f);
        CHECK (! pad.getPerceivedMarker ({ 0.0, 0.0 }, 0.0));
    }

    // The pad's position text is polar by default.
    CHECK (field.positionText ({ true, 0 }).startsWith ("azimuth"));
    p.setCoordinateMode (tlos::SpatialProcessor::CoordinateMode::Cartesian);
    CHECK (field.positionText ({ true, 0 }).startsWith ("x "));
    p.setCoordinateMode (tlos::SpatialProcessor::CoordinateMode::Polar);

    // Mute, solo and exclude from the pad's own functions; the pad paints with the pairs and links (no crash), in both coordinate modes.
    field.toggleMute ({ true, 1 });
    CHECK (value (p, tlos::params::sourceMuteId (1)) == 1.0f);
    field.toggleMute ({ true, 1 });
    field.toggleExclude (4);
    CHECK (p.isSpeakerExcluded (4) && p.getIncludedSpeakers().positions.size() == 5);
    field.refresh();
    field.toggleExclude (4);
    CHECK (field.getShowOverlay());
    for (auto mode : { tlos::SpatialProcessor::CoordinateMode::Polar, tlos::SpatialProcessor::CoordinateMode::Cartesian })
    {
        p.setCoordinateMode (mode);
        field.refresh();
        juce::Image image (juce::Image::ARGB, editor->getWidth(), editor->getHeight(), true);
        juce::Graphics g (image);
        editor->paintEntireComponent (g, true);
    }
    p.setCoordinateMode (tlos::SpatialProcessor::CoordinateMode::Polar);

    // The table windows are named after the plugin, and show azimuth and distance.
    auto& table = editor->showTableWindow (tlos::io::Kind::Sources);
    CHECK (! editor->showTableWindow (tlos::io::Kind::Speakers).getContent().getVirtualModeBox().isVisible());     // no virtual speakers here, so no menu for them
    CHECK (table.getName().startsWith ("VecPan"));

    // The speakers table window has the same "Place speakers on circle" button.
    {
        auto& speakersWindow = editor->showTableWindow (tlos::io::Kind::Speakers);
        auto& content = speakersWindow.getContent();
        auto* button = content.getActionButton();
        CHECK (button != nullptr && button->getButtonText() == "Place speakers on circle" && button->isVisible());
        CHECK (table.getContent().getActionButton() == nullptr);                      // not in the sources window
        CHECK (content.getWidth() >= content.getPreferredWidth() - 1 && button->getRight() <= content.getWidth());
        setParam (p, tlos::params::speakerId (1, 'x'), 2.0f);
        setParam (p, tlos::params::speakerId (1, 'y'), 0.0f);
        const auto before = std::hypot (value (p, tlos::params::speakerId (1, 'x')), value (p, tlos::params::speakerId (1, 'y')));
        CHECK (std::abs (before - 2.0) < 1e-3);
        button->onClick();
        CHECK (std::abs (std::hypot (value (p, tlos::params::speakerId (1, 'x')), value (p, tlos::params::speakerId (1, 'y'))) - 5.0) < 1e-3);
    }
    CHECK (table.getContent().getMainTable().getTable().getHeader().getColumnName (tlos::PositionTable::xColumn).startsWith ("Azimuth"));

    if (argc > 1)
    {
        field.refresh();
        juce::File out (argv[1]);
        out.deleteFile();
        juce::FileOutputStream stream (out);
        juce::PNGImageFormat png;
        CHECK (stream.openedOk() && png.writeImageToStream (editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f), stream));
        std::printf ("wrote %s\n", out.getFullPathName().toRawUTF8());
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
    }

    editor.reset();

    if (failures == 0)
        std::printf ("All editor tests passed\n");
    return failures == 0 ? 0 : 1;
}
