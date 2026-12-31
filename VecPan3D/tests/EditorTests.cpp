// SPDX-FileCopyrightText: 2026 Trond Lossius
// SPDX-License-Identifier: AGPL-3.0-or-later

/** @file EditorTests.cpp
    @brief Editor tests for VecPan3D: the view switch, dragging in each plane, the links from positions in space, the 3D view,
    the panning controls, the author link and explanations. With argv[1] (a folder) writes PNG snapshots of the four views. */

#include "../../shared/tests/HelpChecks.h"
#include "../Source/PluginEditor.h"
#include "../Source/VecPan3DParameters.h"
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
static float value (VecPan3DAudioProcessor& p, const juce::String& id)
{
    return p.getValueTreeState().getRawParameterValue (id)->load();
}

/** Sets a parameter to a real value. */
static void setParam (VecPan3DAudioProcessor& p, const juce::String& id, float v)
{
    auto* prm = p.getValueTreeState().getParameter (id);
    prm->setValueNotifyingHost (prm->convertTo0to1 (v));
}

/** Runs the editor tests. @return 0 if every check passed. */
int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI juceInit;
    using View = VecPan3DField::ViewMode;

    VecPan3DAudioProcessor p;
    juce::AudioProcessor::BusesLayout layout;
    layout.inputBuses.add  (juce::AudioChannelSet::discreteChannels (2));
    layout.outputBuses.add (juce::AudioChannelSet::discreteChannels (12));
    CHECK (p.setBusesLayout (layout));
    p.setPlayConfigDetails (2, 12, 48000.0, 512);
    p.prepareToPlay (48000.0, 512);

    std::unique_ptr<VecPan3DAudioProcessorEditor> editor (static_cast<VecPan3DAudioProcessorEditor*> (p.createEditor()));
    editor->setSize (tlos::SpatialEditor::kBaseWidth, tlos::SpatialEditor::kBaseHeight);
    editor->syncControls();
    auto& pad = editor->getPad();
    pad.refresh();

    CHECK (editor->createShowMenu().getNumItems() == 4);
    CHECK (pad.getViewMode() == View::Top && pad.getViewSwitch().getNumItems() == 4);
    CHECK (tlos::test::findAuthorLink (*editor) != nullptr);

    // Dragging in each plane moves the two coordinates shown and leaves the third.
    const auto set3 = [&p] (float x, float y, float z)
    {
        setParam (p, "src1x", x);
        setParam (p, "src1y", y);
        setParam (p, "src1z", z);
    };
    const auto drag = [&pad] (juce::Point<double> from, juce::Point<double> to)
    {
        pad.refresh();
        pad.pressAt (pad.toView (from.x, from.y), juce::ModifierKeys());
        pad.dragTo (pad.toView (to.x, to.y));
        pad.release();
    };
    const auto is = [&p] (float x, float y, float z)
    {
        return std::abs (value (p, "src1x") - x) < 0.1f && std::abs (value (p, "src1y") - y) < 0.1f && std::abs (value (p, "src1z") - z) < 0.1f;
    };

    set3 (1.0f, 2.0f, 3.0f);
    drag ({ 1.0, 2.0 }, { -2.0, -3.0 });
    CHECK (is (-2.0f, -3.0f, 3.0f));

    pad.setViewMode (View::Side);
    set3 (1.0f, 2.0f, 3.0f);
    drag ({ 2.0, 3.0 }, { -4.0, -2.0 });
    CHECK (is (1.0f, -4.0f, -2.0f));

    pad.setViewMode (View::Back);
    set3 (1.0f, 2.0f, 3.0f);
    drag ({ 1.0, 3.0 }, { -4.0, 1.0 });
    CHECK (is (-4.0f, 2.0f, 1.0f));

    // In the 3D view the front is away from the viewer and up is up.
    pad.setViewMode (View::Space);
    CHECK (pad.project ({ 0.0, 0.0, 1.0 }).at.y < pad.project ({}).at.y);
    CHECK (pad.project ({ 0.0, 3.0, 0.0 }).depth < 0.0f && pad.project ({ 0.0, -3.0, 0.0 }).depth > 0.0f);
    CHECK (p.getValueTreeState().state.getProperty ("padView").equals (4));
    pad.setViewMode (View::Top);

    // The controls of the panning.
    editor->getCentreRadiusSlider().setValue (1.5, juce::sendNotificationSync);
    CHECK (std::abs (value (p, vecpan3d::params::kCentreRadiusId) - 1.5f) < 1e-3f);
    setParam (p, "spk1z", 1.0f);
    editor->getSphereButton().onClick();
    const auto distanceOf = [&p] (int n)
    {
        const auto id = "spk" + juce::String (n);
        return std::hypot (value (p, id + "x"), value (p, id + "y"), value (p, id + "z"));
    };
    CHECK (std::abs (distanceOf (1) - distanceOf (2)) < 1e-3f);

    // Tables, the Selection card and OSC all work in three dimensions.
    {
        set3 (0.0f, 3.0f, 0.0f);
        auto& table = editor->showTableWindow (tlos::io::Kind::Sources).getContent().getMainTable();
        table.refresh();
        const auto& header = table.getTable().getHeader();
        const int elevationColumn = tlos::PositionTable::extraColumn;
        CHECK (header.getColumnName (tlos::PositionTable::xColumn).startsWith ("Azimuth"));
        CHECK (header.getColumnName (elevationColumn).startsWith ("Elevation"));
        table.setValueFromText (0, elevationColumn, "90");
        CHECK (is (0.0f, 0.0f, 3.0f));
        table.setValueFromText (0, elevationColumn, "0");

        set3 (0.0f, 3.0f, 0.0f);
        pad.setSelection ({ 0 });
        editor->syncControls();
        tlos::ScrubField* elevation = nullptr;
        for (const auto& field : editor->getSelectionPanel().getFields())
            if (field->getName() == "Elevation")
                elevation = field.get();
        CHECK (elevation != nullptr);
        if (elevation != nullptr && elevation->onTyped)
        {
            elevation->onTyped ("90");
            CHECK (is (0.0f, 0.0f, 3.0f));
        }

        auto& osc = p.getOscControl();
        CHECK (osc.handleMessage (juce::OSCMessage ("/source/1/z", -2.5f)) && std::abs (value (p, "src1z") + 2.5f) < 1e-3f);
        CHECK (osc.handleMessage (juce::OSCMessage ("/adm/obj/1/aed", 0.0f, 90.0f, 0.5f)));
        CHECK (std::abs (value (p, "src1z") - 5.0f) < 1e-2f && std::abs (value (p, "src1y")) < 1e-2f);
    }

    // Painting every view, with the hints switched on, and snapshots to look at.
    set3 (2.0f, 2.0f, 2.0f);
    setParam (p, "src2x", -3.0f);
    setParam (p, "src2y", -1.0f);
    setParam (p, "src2z", 0.0f);
    pad.setSelection ({ 0 });
    editor->syncControls();
    const juce::File folder (argc > 1 ? juce::String (argv[1]) : juce::String());
    for (const auto view : { View::Top, View::Side, View::Back, View::Space })
    {
        pad.setViewMode (view);
        pad.refresh();
        const auto image = editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f);
        CHECK (image.isValid());
        if (argc > 1)
        {
            const auto out = folder.getChildFile ("vecpan3d-" + juce::String ((int) view) + ".png");
            out.deleteFile();
            juce::FileOutputStream stream (out);
            juce::PNGImageFormat png;
            CHECK (stream.openedOk() && png.writeImageToStream (image, stream));
        }
    }

    {
        p.setShowHints (true);
        editor->syncControls();
        auto* content = editor->getField().getParentComponent();
        juce::StringArray missing;
        tlos::test::findUnexplained (*content, content, &editor->getField(), missing);
        tlos::test::findUnexplained (pad, content, nullptr, missing);
        CHECK (missing.isEmpty());
        if (! missing.isEmpty())
            std::cerr << "Without explanation: " << missing.joinIntoString ("; ") << std::endl;
    }

    editor.reset();

    if (failures == 0)
        std::printf ("All editor tests passed\n");
    return failures == 0 ? 0 : 1;
}
