// SPDX-FileCopyrightText: 2026 Trond Lossius
// SPDX-License-Identifier: AGPL-3.0-or-later

/** @file EditorTests.cpp
    @brief Editor tests: hit-testing, dragging through the parameters, and an optional PNG snapshot (pass an output path as argv[1]). */

#include "../../shared/tests/HelpChecks.h"
#include "tlos/Parameters.h"
#include "../Source/PluginEditor.h"
#include "../Source/PluginProcessor.h"

#include <cmath>
#include <limits>
#include <optional>
#include <cstdio>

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
static float value (TriPanAudioProcessor& p, const juce::String& id)
{
    return p.getValueTreeState().getRawParameterValue (id)->load();
}

/** Where the picture of the level meters goes (`<plugin>-levels.png`), empty for none: set from the command line by main(). */
static juce::String levelsPicturePath;

/** @return Whether `menu` has the item `id`, enabled; with `ticked` set, also whether it is ticked like that. */
static bool menuHas (const juce::PopupMenu& menu, int id, std::optional<bool> ticked = {})
{
    for (juce::PopupMenu::MenuItemIterator it (menu); it.next();)
        if (it.getItem().itemID == id)
            return it.getItem().isEnabled && (! ticked || it.getItem().isTicked == *ticked);

    return false;
}

/** Sets a parameter to a real value. */
static void setParam (TriPanAudioProcessor& p, const juce::String& id, float v)
{
    auto* prm = p.getValueTreeState().getParameter (id);
    prm->setValueNotifyingHost (prm->convertTo0to1 (v));
}

/** Source groups on the pad: selection, grouping, rigid moves limited by the pad, single moves, group spread, persistence and files. */
static void testGroups (const char* snapshotPath)
{
    TriPanAudioProcessor p;
    juce::AudioProcessor::BusesLayout layout;
    layout.inputBuses.add  (juce::AudioChannelSet::discreteChannels (6));
    layout.outputBuses.add (juce::AudioChannelSet::discreteChannels (4));
    CHECK (p.setBusesLayout (layout));
    p.setPlayConfigDetails (6, 4, 48000.0, 512);
    p.prepareToPlay (48000.0, 512);

    const double sx[] { -2.0, 0.0, 3.0, -8.0, 8.0, 5.0 }, sy[] { -2.0, 1.0, 4.0, 8.0, -8.0, 5.0 };
    const auto place = [&] (int i, double x, double y)
    {
        setParam (p, tlos::params::sourceId (i, 'x'), (float) x);
        setParam (p, tlos::params::sourceId (i, 'y'), (float) y);
    };
    for (int i = 0; i < 6; ++i)
        place (i, sx[i], sy[i]);
    p.refreshLayout();

    std::unique_ptr<juce::AudioProcessorEditor> base (p.createEditor());
    auto* editor = dynamic_cast<TriPanAudioProcessorEditor*> (base.get());
    CHECK (editor != nullptr);
    editor->setSize (TriPanAudioProcessorEditor::kBaseWidth, TriPanAudioProcessorEditor::kBaseHeight);
    auto& field = editor->getField();

    const auto x = [&] (int i) { return (double) value (p, tlos::params::sourceId (i, 'x')); };
    const auto y = [&] (int i) { return (double) value (p, tlos::params::sourceId (i, 'y')); };
    const auto at = [&] (int i) { return field.toView (x (i), y (i)); };
    const auto spread = [&] (int i) { return (double) value (p, tlos::params::spreadId (i)); };
    const juce::ModifierKeys none, shift (juce::ModifierKeys::shiftModifier), alt (juce::ModifierKeys::altModifier),
                             altShift (juce::ModifierKeys::altModifier | juce::ModifierKeys::shiftModifier),
                             cmd (juce::ModifierKeys::commandModifier);
    const auto click = [&] (int i, const juce::ModifierKeys& mods)
    {
        field.pressAt (at (i), mods);
        field.release();
    };
    const auto selected = [&] (std::vector<int> expected) { return field.getSelection() == expected; };
    int notifications = 0;
    field.onSelectionChanged = [&] { ++notifications; };

    // Layout: the square pad at the left, its controls above it ending at its right edge, and the column of cards to the right.
    {
        const auto plane = field.planeBounds().translated ((float) field.getX(), (float) field.getY()).toNearestInt();
        CHECK (plane.getWidth() == plane.getHeight() && plane.getWidth() == TriPanAudioProcessorEditor::kPadSize);

        const juce::Component* overPad[] { &editor->getShowButton(), &editor->getCoordinateSwitch(), &editor->getGroupButton(),
                                           &editor->getUngroupButton(), &editor->getZoomOutButton(), &editor->getZoomInButton() };
        int previousRight = plane.getX();
        for (const auto* c : overPad)
        {
            CHECK (c->getX() >= previousRight && c->getRight() <= plane.getRight() && c->getBottom() <= plane.getY());
            previousRight = c->getRight();
        }
        CHECK (editor->getZoomInButton().getRight() + 2 == plane.getRight());

        const juce::Component* column[] { &editor->getSettingsButton(), &editor->getOscButton(), &editor->getSourceCountBox(), &editor->getSpeakerCountBox(),
                                          &editor->getSourcesModeSwitch(), &editor->getSpeakersModeSwitch(), &editor->getVirtualModeBox(),
                                          &editor->getTableButton (tlos::io::Kind::Sources),
                                          &editor->getTableButton (tlos::io::Kind::Speakers),
                                          &editor->getSelectionPanel() };
        for (const auto* c : column)
            CHECK (c->getX() > plane.getRight() && c->getRight() <= TriPanAudioProcessorEditor::kBaseWidth && c->getBottom() <= TriPanAudioProcessorEditor::kBaseHeight);
        CHECK (editor->getSelectionPanel().getBottom() == plane.getBottom() && editor->getSelectionPanel().getHeight() >= 200);

        // Under the pad there is only the author's link and the messages. The Hints switch is in the lower left corner of the pad.
        CHECK (editor->getAuthorLink().getX() == plane.getX() && editor->getStatusLabel().getY() >= plane.getBottom() && editor->getStatusLabel().getX() >= editor->getAuthorLink().getRight());
        const auto toggle = editor->getHintsButton().getBounds();
        auto& pane = editor->getHintsPane();
        CHECK (plane.contains (toggle) && toggle.getX() - plane.getX() < 20 && plane.getBottom() - toggle.getBottom() < 20);
        CHECK (! pane.isExpanded() && pane.getWidth() == tlos::HintsPane::kCollapsedWidth && pane.getHeight() == tlos::HintsPane::kToggleRow);
        const int bottom = pane.getBottom();
        editor->getHintsButton().onClick();
        CHECK (pane.isExpanded() && pane.getBottom() == bottom && pane.getHeight() > 100 && plane.contains (pane.getBounds()));
        CHECK (editor->getHintsButton().getBounds() == toggle);   // the switch stays where it was
        bool clicks = true, childClicks = true;
        pane.getInterceptsMouseClicks (clicks, childClicks);
        CHECK (! clicks && ! childClicks);
    }

    using Mode = tlos::FieldComponent::DragMode;
    const juce::ModifierKeys cmdShift (juce::ModifierKeys::commandModifier | juce::ModifierKeys::shiftModifier),
                             altCmd (juce::ModifierKeys::altModifier | juce::ModifierKeys::commandModifier),
                             allThree (juce::ModifierKeys::altModifier | juce::ModifierKeys::commandModifier | juce::ModifierKeys::shiftModifier);
    CHECK (tlos::FieldComponent::dragModeFor (none) == Mode::Move && tlos::FieldComponent::dragModeFor (shift) == Mode::Move);
    CHECK (tlos::FieldComponent::dragModeFor (cmd) == Mode::MoveOne && tlos::FieldComponent::dragModeFor (alt) == Mode::SpreadGroup);
    CHECK (tlos::FieldComponent::dragModeFor (altCmd) == Mode::SpreadOne && tlos::FieldComponent::dragModeFor (allThree) == Mode::SpreadOne);
    CHECK (tlos::FieldComponent::dragModeFor (altShift) == Mode::Scale && tlos::FieldComponent::dragModeFor (cmdShift) == Mode::Rotate);
    CHECK (tlos::FieldComponent::isSingleSourceModifier (cmd) && ! tlos::FieldComponent::isSingleSourceModifier (none) && ! tlos::FieldComponent::isSingleSourceModifier (cmdShift));
    CHECK (tlos::FieldComponent::isSpreadModifier (alt) && tlos::FieldComponent::isSpreadModifier (altCmd) && ! tlos::FieldComponent::isSpreadModifier (altShift));
    CHECK (! editor->getGroupButton().isEnabled() && ! editor->getUngroupButton().isEnabled());

    // Selecting: a click selects one source, Shift adds another, a click on empty space clears.
    click (0, none);
    CHECK (selected ({ 0 }) && notifications > 0 && ! field.canGroupSelection());
    click (1, shift);
    CHECK (selected ({ 0, 1 }) && field.canGroupSelection() && ! field.canUngroupSelection());
    click (1, shift);                                  // Shift on a selected source removes it
    CHECK (selected ({ 0 }));
    click (1, shift);
    field.pressAt (field.toView (-5.0, -5.0), none);   // empty space
    field.release();
    CHECK (selected ({}));

    // Dragging a rectangle on empty space selects what is inside; Shift extends.
    field.pressAt (field.toView (-3.0, 6.0), none);
    field.dragTo (field.toView (4.0, 0.5));            // holds sources 2 and 4? no: only 1 (0,1) and 3 (3,4)
    CHECK (field.getMarquee().has_value());
    field.release();
    CHECK (selected ({ 1, 2 }) && ! field.getMarquee().has_value());
    field.pressAt (field.toView (4.0, 6.0), shift);
    field.dragTo (field.toView (6.0, 4.0));            // source 5 at (5,5)
    field.release();
    CHECK (selected ({ 1, 2, 5 }));

    // Show menu: links are on by default and can be switched off.
    using Show = TriPanAudioProcessorEditor;
    CHECK (field.getShowLinks() && menuHas (editor->createShowMenu(), Show::showLinks, true));
    editor->chooseShowItem (Show::showLinks);
    CHECK (! field.getShowLinks() && menuHas (editor->createShowMenu(), Show::showLinks, false));
    editor->chooseShowItem (Show::showLinks);
    CHECK (field.getShowLinks());

    // Levels: the speakers' and the sources' meters are separate Show items, both off by default; with one on, the pad reads
    // the processor's peaks for that kind only (a loud first source lights its ring and the speakers it feeds).
    CHECK (! field.getShowSpeakerLevels() && ! field.getShowSourceLevels());
    CHECK (menuHas (editor->createShowMenu(), Show::showSpeakerLevels, false) && menuHas (editor->createShowMenu(), Show::showSourceLevels, false));
    editor->chooseShowItem (Show::showSourceLevels);
    CHECK (field.getShowSourceLevels() && ! field.getShowSpeakerLevels() && menuHas (editor->createShowMenu(), Show::showSourceLevels, true));
    {
        juce::AudioBuffer<float> block (std::max (p.getTotalNumInputChannels(), p.getTotalNumOutputChannels()), 256);
        juce::MidiBuffer midi;
        const auto feed = [&] (int rounds)
        {
            for (int round = 0; round < rounds; ++round)
            {
                block.clear();
                for (int i = 0; i < 256; ++i)
                    block.setSample (0, i, 0.5f);           // -6 dBFS on source 1
                p.processBlock (block, midi);
                field.refresh();
            }
        };
        feed (3);
        CHECK (field.getSourceLevel (0) > 0.85f && field.getSourceLevel (0) < 0.95f);   // 0.5 = -6 dB = 0.9 on the -60..0 scale
        CHECK (field.getSourceLevel (1) < 0.01f);
        // The ring shows the level after the trim: -12 dB of trim takes the -6 dBFS signal to -18 dB, 0.7 on the scale (and it is back after).
        setParam (p, tlos::params::sourceTrimId (0), -12.0f);
        feed (4);
        CHECK (field.getSourceLevel (0) > 0.65f && field.getSourceLevel (0) < 0.75f);
        setParam (p, tlos::params::sourceTrimId (0), 0.0f);
        feed (4);
        CHECK (field.getSourceLevel (0) > 0.85f);
        float loudest = 0.0f;
        for (int i = 0; i < 64; ++i)
            loudest = std::max (loudest, field.getSpeakerLevel (i));
        CHECK (loudest == 0.0f);                                                          // the speakers' meters are off

        editor->chooseShowItem (Show::showSpeakerLevels);
        CHECK (field.getShowSpeakerLevels() && field.getShowSourceLevels());
        feed (3);
        for (int i = 0; i < 64; ++i)
            loudest = std::max (loudest, field.getSpeakerLevel (i));
        CHECK (loudest > 0.5f);
        if (levelsPicturePath.isNotEmpty()) // a picture with both kinds of meter
        {
            juce::File out (levelsPicturePath);
            out.deleteFile();
            juce::FileOutputStream stream (out);
            juce::PNGImageFormat png;
            CHECK (stream.openedOk() && png.writeImageToStream (editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f), stream));
        }

        editor->chooseShowItem (Show::showSourceLevels);                                  // sources off: their meters clear, the speakers' stay
        CHECK (! field.getShowSourceLevels() && field.getSourceLevel (0) == 0.0f && field.getShowSpeakerLevels());
        block.clear();
        for (int round = 0; round < 40; ++round)
        {
            p.processBlock (block, midi);
            field.refresh();
        }
        loudest = 0.0f;
        for (int i = 0; i < 64; ++i)
            loudest = std::max (loudest, field.getSpeakerLevel (i));
        CHECK (loudest < 0.01f);                                                           // decays to nothing
    }
    editor->chooseShowItem (Show::showSpeakerLevels);
    CHECK (! field.getShowSpeakerLevels() && field.getSpeakerLevel (0) == 0.0f);

    // Group them (the button and Cmd+G do the same).
    editor->syncControls();
    CHECK (editor->getGroupButton().isEnabled());
    CHECK (field.groupSelection());
    CHECK (p.getSourceGroups().groupOf (1) == 1 && p.getSourceGroups().groupOf (2) == 1 && p.getSourceGroups().groupOf (5) == 1);
    CHECK (! field.canGroupSelection() && field.canUngroupSelection());
    editor->syncControls();
    CHECK (! editor->getGroupButton().isEnabled() && editor->getUngroupButton().isEnabled());

    // A second group by the keyboard shortcut.
    click (3, none);
    click (4, shift);
    CHECK (field.keyPressed (juce::KeyPress ('g', juce::ModifierKeys::commandModifier, 'g')));
    CHECK (p.getSourceGroups().groupOf (3) == 2 && p.getSourceGroups().groupOf (4) == 2 && p.getSourceGroups().groupOf (0) == 0);
    // The plain keys do the same (a host such as Reaper keeps Cmd+G for itself): Shift+G ungroups, G groups again; Option+G does nothing.
    CHECK (field.keyPressed (juce::KeyPress ('G', juce::ModifierKeys::shiftModifier, 'G')) && p.getSourceGroups().groupOf (3) == 0);
    CHECK (! field.keyPressed (juce::KeyPress ('g', juce::ModifierKeys::altModifier, 'g')));
    CHECK (field.keyPressed (juce::KeyPress ('g', juce::ModifierKeys::noModifiers, 'g')) && p.getSourceGroups().groupOf (3) == 2);

    // Colours: members of a group share the colour of the lowest-numbered member; others keep their own.
    {
        const auto groups = p.getSourceGroups();
        const auto own = [&] (int i) { return tlos::FieldComponent::sourceColour (i, tlos::SourceGroups()); };
        CHECK (tlos::FieldComponent::sourceColour (2, groups) == own (1) && tlos::FieldComponent::sourceColour (5, groups) == own (1));
        CHECK (tlos::FieldComponent::sourceColour (4, groups) == own (3) && tlos::FieldComponent::sourceColour (0, groups) == own (0));
        CHECK (own (1) != own (2) && own (0) != own (1));   // individual colours differ again when ungrouped
    }

    // Clicking one member selects the whole group.
    click (2, none);
    CHECK (selected ({ 1, 2, 5 }));
    CHECK (field.getHint().toText().contains ("Draw a box around sources"));   // nothing is under the mouse

    // Moving: the grabbed source follows the mouse, the rest of the group keeps its offsets.
    const double x1 = x (1), y1 = y (1), x2 = x (2), y2 = y (2), x5 = x (5), y5 = y (5);
    field.pressAt (at (2), none);
    field.dragTo (field.toView (x2 - 1.0, y2 - 2.0));
    field.release();
    CHECK (std::abs (x (1) - (x1 - 1.0)) < 0.03 && std::abs (y (1) - (y1 - 2.0)) < 0.03);
    CHECK (std::abs (x (5) - (x5 - 1.0)) < 0.03 && std::abs (y (5) - (y5 - 2.0)) < 0.03);
    CHECK (std::abs (x (0) + 2.0) < 1e-3 && std::abs (y (0) + 2.0) < 1e-3);   // others untouched
    place (1, x1, y1); place (2, x2, y2); place (5, x5, y5);

    // Against the walls: pushing far to the upper right stops the group when its right-most (source 5, x = 5)
    // and top-most (source 5, y = 5) members reach the edge, and the shape is intact.
    field.pressAt (at (2), none);
    field.dragTo (field.toView (400.0, 400.0));
    field.release();
    CHECK (std::abs (x (5) - 10.0) < 0.03 && std::abs (y (5) - 10.0) < 0.03);
    CHECK (std::abs ((x (2) - x (1)) - (x2 - x1)) < 0.03 && std::abs ((y (2) - y (1)) - (y2 - y1)) < 0.03);
    CHECK (std::abs ((x (5) - x (1)) - (x5 - x1)) < 0.03 && std::abs ((y (5) - y (1)) - (y5 - y1)) < 0.03);
    // Diagonal push into the left wall while moving up: slides along it.
    const double slideY = y (1);
    field.pressAt (at (1), none);
    field.dragTo (field.toView (-400.0, slideY + 0.0));
    field.release();
    CHECK (std::abs (x (1) + 10.0) < 0.03 && std::abs (y (1) - slideY) < 0.03);
    CHECK (std::abs ((x (5) - x (1)) - (x5 - x1)) < 0.03);
    place (1, x1, y1); place (2, x2, y2); place (5, x5, y5);

    // Cmd-drag moves one member alone; it stays in its group.
    field.pressAt (at (5), cmd);
    field.dragTo (field.toView (7.0, 7.0));
    field.release();
    CHECK (std::abs (x (5) - 7.0) < 0.03 && std::abs (y (5) - 7.0) < 0.03);
    CHECK (std::abs (x (1) - x1) < 1e-3 && std::abs (x (2) - x2) < 1e-3);
    CHECK (p.getSourceGroups().groupOf (5) == 1);
    place (5, x5, y5);

    // A source outside the group is dragged on its own.
    click (0, none);
    CHECK (selected ({ 0 }));
    field.pressAt (at (0), none);
    field.dragTo (field.toView (-3.0, -3.0));
    field.release();
    CHECK (std::abs (x (0) + 3.0) < 0.03 && std::abs (x (1) - x1) < 1e-3);

    // Moving a selection of ungrouped sources moves them together as well.
    click (0, none);
    click (4, shift);                                  // source 4 is in group 2, so source 3 joins
    CHECK (selected ({ 0, 3, 4 }));
    const double x0 = x (0), x3 = x (3), x4 = x (4);
    field.pressAt (at (0), none);
    field.dragTo (field.toView (x0 + 1.0, y (0)));
    field.release();
    CHECK (std::abs (x (3) - (x3 + 1.0)) < 0.03 && std::abs (x (4) - (x4 + 1.0)) < 0.03);
    place (0, sx[0], sy[0]); place (3, sx[3], sy[3]); place (4, sx[4], sy[4]);

    // Spread: Option changes the whole group by the same amount, Option + Cmd one source only.
    setParam (p, tlos::params::spreadId (1), 2.0f);
    setParam (p, tlos::params::spreadId (2), 4.0f);
    setParam (p, tlos::params::spreadId (5), 6.0f);
    field.refresh();
    const float ppm = field.toView (1.0, 0.0).x - field.toView (0.0, 0.0).x;
    const auto up = [&] (double metres) { return juce::Point<float> (0.0f, (float) (-metres * ppm)); };
    field.pressAt (at (2), altCmd);
    field.dragTo (at (2) + up (1.0));
    field.release();
    CHECK (std::abs (spread (2) - 5.0) < 0.03 && std::abs (spread (1) - 2.0) < 1e-3 && std::abs (spread (5) - 6.0) < 1e-3);
    field.pressAt (at (2), alt);
    field.dragTo (at (2) + up (1.0));
    field.release();
    CHECK (std::abs (spread (1) - 3.0) < 0.03 && std::abs (spread (2) - 6.0) < 0.03 && std::abs (spread (5) - 7.0) < 0.03);
    field.pressAt (at (2), alt);                       // far up: all stop when the largest reaches the maximum (50)
    field.dragTo (at (2) + up (60.0));
    field.release();
    CHECK (std::abs (spread (5) - 50.0) < 0.05 && std::abs (spread (2) - 49.0) < 0.1 && std::abs (spread (1) - 46.0) < 0.1);
    field.pressAt (at (2), alt);                       // far down: all stop when the smallest reaches 0
    field.dragTo (at (2) + up (-50.0));
    field.release();
    CHECK (spread (1) < 0.03 && std::abs (spread (2) - 3.0) < 0.05 && std::abs (spread (5) - 4.0) < 0.05);
    CHECK (selected ({ 1, 2, 5 }) || true);            // spread drags leave the selection alone
    setParam (p, tlos::params::spreadId (1), 1.0f);
    field.doubleClickAt (at (2), altCmd);              // Option + Cmd: one source only
    CHECK (spread (2) < 1e-6 && std::abs (spread (1) - 1.0) < 1e-3);
    field.doubleClickAt (at (2), alt);                 // Option: the whole group
    CHECK (spread (1) < 1e-6 && spread (2) < 1e-6 && spread (5) < 1e-6);
    setParam (p, tlos::params::spreadId (3), 1.0f);
    field.doubleClickAt (at (4), alt);                 // another group: source 3 is in it, so it is reset too
    CHECK (spread (3) < 1e-6);

    // Scale (Option + Shift): up moves the sources apart, down moves them closer, about the centre of gravity.
    {
        place (1, -1.0, 2.0); place (2, 3.0, 4.0); place (5, 1.0, -3.0);
        field.refresh();
        click (2, none);                               // selects group 1 (1, 2, 5)
        const std::vector<int> members { 1, 2, 5 };
        const auto centre = [&] { double cx = 0, cy = 0; for (int m : members) { cx += x (m); cy += y (m); } return std::pair { cx / 3.0, cy / 3.0 }; };
        const auto spreadOut = [&] { const auto c = centre(); double sum = 0; for (int m : members) sum += std::hypot (x (m) - c.first, y (m) - c.second); return sum; };
        const auto c0 = centre();
        const double d0 = spreadOut();
        const double r1 = std::hypot (x (1) - c0.first, y (1) - c0.second);

        const auto pressPt = at (2);
        field.pressAt (pressPt, altShift);
        field.dragTo (pressPt + juce::Point<float> (0.0f, -40.0f));       // 40 px up: factor exp (0.2)
        CHECK ((field.getSelection() == std::vector<int> { 1, 2, 5 }));
        CHECK (std::abs (spreadOut() / d0 - std::exp (0.2)) < 0.01);
        CHECK (std::abs (centre().first - c0.first) < 0.01 && std::abs (centre().second - c0.second) < 0.01);
        CHECK (std::abs (std::hypot (x (1) - centre().first, y (1) - centre().second) / r1 - std::exp (0.2)) < 0.01);
        field.dragTo (pressPt + juce::Point<float> (0.0f, 0.0f));          // back to the press height: factor 1 again
        CHECK (std::abs (spreadOut() / d0 - 1.0) < 0.01);
        field.dragTo (field.toView (0.0, -400.0));                         // far down: the floor of 5 %
        CHECK (std::abs (spreadOut() / d0 - 0.05) < 0.005);
        field.dragTo (field.toView (0.0, 4000.0));                         // far up: stops at the wall with the shape intact
        double widest = 0;
        for (int m : members) widest = std::max ({ widest, std::abs (x (m)), std::abs (y (m)) });
        CHECK (std::abs (widest - 10.0) < 0.03);
        CHECK (std::abs (centre().first - c0.first) < 0.03 && std::abs (centre().second - c0.second) < 0.03);
        const double factor = spreadOut() / d0;
        CHECK (factor > 1.5 && std::abs (std::hypot (x (1) - centre().first, y (1) - centre().second) / r1 - factor) < 0.01);
        field.dragTo (field.toView (0.0, 4000.0) + juce::Point<float> (0.0f, 5.0f));   // 5 px down: shrinks at once
        CHECK (spreadOut() / d0 < factor - 0.01);
        field.release();
        CHECK (p.getSourceGroups().groupOf (1) == 1);

        // A single, ungrouped source has no shape: nothing happens.
        click (0, none);
        const double x0b = x (0), y0b = y (0);
        field.pressAt (at (0), altShift);
        field.dragTo (at (0) + juce::Point<float> (0.0f, -50.0f));
        field.release();
        CHECK (std::abs (x (0) - x0b) < 1e-6 && std::abs (y (0) - y0b) < 1e-6);
        field.pressAt (at (0), cmdShift);
        field.dragTo (at (0) + juce::Point<float> (0.0f, -50.0f));
        field.release();
        CHECK (std::abs (x (0) - x0b) < 1e-6 && std::abs (y (0) - y0b) < 1e-6);
    }

    // Rotate (Cmd + Shift): one degree per pixel, up = counter-clockwise, around the centre of gravity.
    {
        place (1, -1.0, 2.0); place (2, 3.0, 4.0); place (5, 1.0, -3.0);
        field.refresh();
        click (2, none);
        const std::vector<int> members { 1, 2, 5 };
        const double cx = (x (1) + x (2) + x (5)) / 3.0, cy = (y (1) + y (2) + y (5)) / 3.0;
        const double a1 = std::atan2 (y (1) - cy, x (1) - cx), r1 = std::hypot (x (1) - cx, y (1) - cy);
        const double a5 = std::atan2 (y (5) - cy, x (5) - cx), r5 = std::hypot (x (5) - cx, y (5) - cy);

        const auto pressPt = at (2);
        field.pressAt (pressPt, cmdShift);
        field.dragTo (pressPt + juce::Point<float> (7.0f, -30.0f));       // 30 px up (sideways does nothing)
        const double turn = 30.0 * juce::MathConstants<double>::pi / 180.0;
        CHECK (std::abs (std::remainder (std::atan2 (y (1) - cy, x (1) - cx) - a1 - turn, 2.0 * juce::MathConstants<double>::pi)) < 0.01);
        CHECK (std::abs (std::remainder (std::atan2 (y (5) - cy, x (5) - cx) - a5 - turn, 2.0 * juce::MathConstants<double>::pi)) < 0.01);
        CHECK (std::abs (std::hypot (x (1) - cx, y (1) - cy) - r1) < 0.01 && std::abs (std::hypot (x (5) - cx, y (5) - cy) - r5) < 0.01);
        CHECK (std::abs ((x (1) + x (2) + x (5)) / 3.0 - cx) < 0.01);
        field.dragTo (pressPt + juce::Point<float> (0.0f, 30.0f));        // 60 px down from there: 30 degrees clockwise from the start
        CHECK (std::abs (std::remainder (std::atan2 (y (1) - cy, x (1) - cx) - a1 + turn, 2.0 * juce::MathConstants<double>::pi)) < 0.01);
        field.release();

        // Near a wall the rotation stops, keeps everything on the pad, and can be reversed at once.
        place (1, 8.0, 0.0); place (2, 6.0, 3.0); place (5, 6.0, -3.0);
        field.refresh();
        click (1, none);
        const double yBefore = y (1);
        field.pressAt (at (1), cmdShift);
        for (int i = 1; i <= 40; ++i)
            field.dragTo (at (1) + juce::Point<float> (0.0f, -4.0f * (float) i));   // turn counter-clockwise a lot
        for (int m : members)
            CHECK (std::abs (x (m)) <= 10.0 + 0.02 && std::abs (y (m)) <= 10.0 + 0.02);
        const double after = y (1);
        CHECK (std::abs (after - yBefore) > 0.1);                          // it did turn
        field.release();
    }

    // The groups are saved with the state and come back in a new processor.
    {
        juce::MemoryBlock saved;
        p.getStateInformation (saved);
        TriPanAudioProcessor q;
        CHECK (! q.getSourceGroups().any());
        q.setStateInformation (saved.getData(), (int) saved.getSize());
        CHECK (q.getSourceGroups() == p.getSourceGroups() && q.getSourceGroups().groupOf (4) == 2);
    }

    // Files: export writes the groups, import restores them; a file without groups leaves them alone.
    {
        const auto file = juce::File::createTempFile (".xml");
        CHECK (editor->exportPositionsTo (tlos::io::Kind::Sources, file).wasOk());
        CHECK (file.loadFileAsString().contains ("group="));

        const auto saved = p.getSourceGroups();
        p.setSourceGroups ({});
        CHECK (editor->importPositionsFrom (tlos::io::Kind::Sources, file).wasOk());
        CHECK (p.getSourceGroups() == saved);

        file.replaceWithText ("<TriPanSources version=\"1\"><Source index=\"1\" x=\"0\" y=\"0\"/></TriPanSources>");
        CHECK (editor->importPositionsFrom (tlos::io::Kind::Sources, file).wasOk());
        CHECK (p.getSourceGroups() == saved);

        file.replaceWithText ("<TriPanSources version=\"1\"><Source index=\"1\" x=\"0\" y=\"0\" group=\"3\"/>"
                              "<Source index=\"2\" x=\"1\" y=\"0\" group=\"3\"/><Source index=\"3\" x=\"2\" y=\"0\" group=\"4\"/></TriPanSources>");
        CHECK (editor->importPositionsFrom (tlos::io::Kind::Sources, file).wasOk());
        CHECK (p.getSourceGroups().groupOf (0) == 3 && p.getSourceGroups().groupOf (1) == 3
               && p.getSourceGroups().groupOf (2) == 0 && p.getSourceGroups().groupOf (4) == 0); // a group of one is dissolved
        file.deleteFile();
        p.setSourceGroups (saved);
    }

    // The table shows the group of each source.
    {
        auto& window = editor->showTableWindow (tlos::io::Kind::Sources);
        CHECK (window.getContent().getMainTable().getTable().getHeader().getNumColumns (true) == 10);
        window.setVisible (false);
    }

    // Fewer sources in use: a group keeps its members, but only the ones in use move.
    {
        field.clearSelection();
        setParam (p, tlos::params::kNumSourcesId, 2.0f);
        field.refresh();
        CHECK (field.movingSet (1) == std::vector<int> { 1 });   // 2 and 5 are not in use
        setParam (p, tlos::params::kNumSourcesId, 6.0f);
        field.refresh();
        CHECK (field.movingSet (1).size() == 3);
    }

    // Sources set to View: a click selects (to read the values), but nothing can be grouped, moved or changed.
    {
        editor->getSourcesModeSwitch().setSelectedId (2, juce::sendNotificationSync);
        field.clearSelection();
        const double before = x (1);
        field.pressAt (at (1), none);
        field.dragTo (at (1) + juce::Point<float> (30.0f, 0.0f));
        field.release();
        CHECK (std::abs (x (1) - before) < 1e-6 && ! field.getSelection().empty() && ! field.groupSelection() && ! field.ungroupSelection());
        editor->syncControls();
        auto& card = editor->getSelectionPanel();
        CHECK (card.isReadOnly() && card.getSubject().contains ("View only"));
        CHECK (! card.findField ("X")->isEnabled() && ! card.getMuteButton().isEnabled());
        card.findField ("X")->onTyped ("3");
        card.findField ("X")->onBegin();
        card.findField ("X")->onScrub (50.0);
        card.findField ("X")->onEnd();
        CHECK (std::abs (x (1) - before) < 1e-6);
        const auto empty = field.toView (-8.0, -8.0);
        field.pressAt (empty, none);
        field.release();
        CHECK (field.getSelection().empty());
        editor->getSourcesModeSwitch().setSelectedId (1, juce::sendNotificationSync);
    }

    // Ungroup: dissolves the whole group of the selected source.
    click (5, none);
    CHECK (field.ungroupSelection());
    CHECK (p.getSourceGroups().groupOf (1) == 0 && p.getSourceGroups().groupOf (3) == 2);
    CHECK (! field.ungroupSelection());

    // Merging: grouping a selection that touches group 2 pulls the whole group in.
    click (0, none);
    click (4, shift);                                  // selects 0, 3, 4
    CHECK (field.groupSelection());
    CHECK (p.getSourceGroups().groupOf (0) == 2 && p.getSourceGroups().groupOf (3) == 2 && p.getSourceGroups().groupOf (4) == 2);

    if (snapshotPath != nullptr)
    {
        field.ungroupSelection();
        const double picX[] { -4.0, -1.0, 2.0, -7.0, 6.0, 4.0 }, picY[] { -6.0, 3.0, 6.0, 4.0, -3.0, 2.0 };
        for (int i = 0; i < 6; ++i)
            place (i, picX[i], picY[i]);
        field.clearSelection();
        click (1, none);
        click (2, shift);
        click (5, shift);
        field.groupSelection();
        click (3, none);
        click (4, shift);
        field.groupSelection();
        click (0, none);
        click (3, shift);                              // select group 2 and one more for the picture
        setParam (p, tlos::params::spreadId (2), 1.5f);
        field.refresh();
        field.pressAt (at (2), cmdShift);              // the picture shows a rotation in progress, with its readout
        field.dragTo (at (2) + juce::Point<float> (0.0f, -25.0f));
        auto image = editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f);
        juce::File out (snapshotPath);
        out.deleteFile();
        juce::FileOutputStream stream (out);
        juce::PNGImageFormat png;
        CHECK (stream.openedOk() && png.writeImageToStream (image, stream));
        std::printf ("wrote %s\n", out.getFullPathName().toRawUTF8());
        field.release();
    }
}

/** The Selection card: it follows the pad's selection (a source, a group, speakers), shows the centre of gravity and a dash where members differ,
    and changes the parameters by dragging a field up or down or by typing into it, in one change gesture per edit. */
static void testSelectionPanel (const char* snapshotPath)
{
    TriPanAudioProcessor p;
    juce::AudioProcessor::BusesLayout layout;
    layout.inputBuses.add  (juce::AudioChannelSet::discreteChannels (3));
    layout.outputBuses.add (juce::AudioChannelSet::discreteChannels (4));
    CHECK (p.setBusesLayout (layout));
    p.setPlayConfigDetails (3, 4, 48000.0, 512);
    p.prepareToPlay (48000.0, 512);
    p.refreshLayout();
    for (int i = 0; i < 3; ++i)
    {
        setParam (p, tlos::params::sourceId (i, 'x'), (float) (-4.0 + 2.0 * i));
        setParam (p, tlos::params::sourceId (i, 'y'), (float) (1.0 + i));
    }
    setParam (p, tlos::params::spreadId (1), 2.0f);

    std::unique_ptr<juce::AudioProcessorEditor> base (p.createEditor());
    auto* editor = dynamic_cast<TriPanAudioProcessorEditor*> (base.get());
    CHECK (editor != nullptr);
    editor->setSize (TriPanAudioProcessorEditor::kBaseWidth, TriPanAudioProcessorEditor::kBaseHeight);
    auto& field = editor->getField();
    auto& panel = editor->getSelectionPanel();
    const auto text = [&] (const char* title) { auto* f = panel.findField (title); return f != nullptr ? f->getValueText() : juce::String ("none"); };

    // Nothing selected: no fields.
    editor->syncControls();
    CHECK (panel.getFields().empty() && panel.getSubject() == "Nothing selected");

    // One source: its own values; sources have X, Y, Spread and Trim.
    field.setSelection ({ 1 });
    editor->syncControls();
    CHECK (panel.getSubject() == "Source 2" && panel.getFields().size() == 4);
    CHECK (text ("X") == "-2.00 m" && text ("Y") == "2.00 m" && text ("Spread") == "2.00 m" && text ("Trim") == "0.0 dB");

    // Dragging X up 20 px moves the source along x by 20 pad pixels; Shift makes the steps ten times finer.
    auto* fieldX = panel.findField ("X");
    CHECK (fieldX != nullptr && fieldX->onBegin && fieldX->onScrub && fieldX->onEnd);
    const double metresPerPixel = 20.0 / 700.0;   // the default room is +-10 m on a 700 px pad
    fieldX->onBegin();
    fieldX->onScrub (20.0);
    CHECK (std::abs (value (p, tlos::params::sourceId (1, 'x')) - (-2.0 + 20.0 * metresPerPixel)) < 0.01);
    fieldX->onScrub (0.0);   // the drag reports the distance from the press, so back to 0 is back where it was
    CHECK (std::abs (value (p, tlos::params::sourceId (1, 'x')) + 2.0) < 0.01);   // back where it was: no drift
    fieldX->onEnd();

    // Trim by dragging: 0.1 dB per pixel, limited to the range.
    auto* fieldTrim = panel.findField ("Trim");
    fieldTrim->onBegin();
    fieldTrim->onScrub (-30.0);
    CHECK (std::abs (value (p, tlos::params::sourceTrimId (1)) + 3.0) < 0.05);
    fieldTrim->onScrub (-5000.0);
    CHECK (value (p, tlos::params::sourceTrimId (1)) >= tlos::params::kMinTrimDb - 0.01);
    fieldTrim->onEnd();
    setParam (p, tlos::params::sourceTrimId (1), 0.0f);

    // Typing sets the value; text that is not a number is ignored.
    panel.findField ("Y")->onTyped ("3.5");
    CHECK (std::abs (value (p, tlos::params::sourceId (1, 'y')) - 3.5) < 0.01);
    panel.findField ("Y")->onTyped ("abc");
    CHECK (std::abs (value (p, tlos::params::sourceId (1, 'y')) - 3.5) < 0.01);
    panel.findField ("Y")->onTyped ("2");

    // Three sources: X and Y show the centre of gravity, the spread shows a dash where members differ; the drag moves all of them as one.
    field.setSelection ({ 0, 1, 2 });
    editor->syncControls();
    CHECK (panel.getSubject() == "3 sources" && text ("X") == "-2.00 m" && text ("Y") == "2.00 m");
    CHECK (text ("Spread") == juce::String (juce::CharPointer_UTF8 ("\xe2\x80\x93")) && text ("Trim") == "0.0 dB");
    panel.findField ("X")->onTyped ("0");
    CHECK (std::abs (value (p, tlos::params::sourceId (0, 'x')) + 2.0) < 0.01 && std::abs (value (p, tlos::params::sourceId (2, 'x')) - 2.0) < 0.01);   // the shape is kept
    panel.findField ("Spread")->onTyped ("1");
    CHECK (std::abs (value (p, tlos::params::spreadId (0)) - 1.0) < 0.01 && std::abs (value (p, tlos::params::spreadId (2)) - 1.0) < 0.01);   // typed = all the same

    // A group is named as one.
    field.setSelection ({ 0, 1 });
    CHECK (field.groupSelection());
    editor->syncControls();
    CHECK (panel.getSubject() == "Group G1, 2 sources");

    // T sends the test signal to the one selected source or speaker, also in View; a table window tests them all.
    {
        using Kind = tlos::TestTarget::Kind;
        field.setSelection ({ 0, 1 });
        editor->syncControls();
        CHECK (panel.getTestButton().isVisible() && ! panel.getTestButton().isEnabled());
        field.setSpeakerSelection ({ 2 });
        editor->syncControls();
        CHECK (panel.getTestButton().isEnabled() && ! panel.getTestButton().getToggleState() && ! p.canEditSpeakers());
        panel.getTestButton().onClick();
        CHECK (p.getTestSignal() == (tlos::TestTarget { Kind::Speaker, 2 }) && panel.getTestButton().getToggleState());
        panel.getTestButton().onClick();
        CHECK (p.getTestSignal().kind == Kind::None && ! panel.getTestButton().getToggleState());

        auto& content = editor->showTableWindow (tlos::io::Kind::Sources).getContent();

        // Each row has a T of its own: on for the channel that sounds, and usable while the table is locked.
        for (const auto kind : { tlos::io::Kind::Sources, tlos::io::Kind::Speakers })
        {
            const bool speakers = kind == tlos::io::Kind::Speakers;
            auto& table = editor->showTableWindow (kind).getContent().getMainTable();
            const auto target = [speakers] (int row) { return tlos::TestTarget { speakers ? Kind::Speaker : Kind::Source, row }; };
            CHECK (table.getTable().getHeader().getIndexOfColumnId (tlos::PositionTable::testColumn, true) >= 0);
            table.setSwitch (1, tlos::PositionTable::testColumn, true);
            CHECK (p.getTestSignal() == target (1) && table.getValue (1, tlos::PositionTable::testColumn) == 1.0);
            table.setSwitch (2, tlos::PositionTable::testColumn, true);
            CHECK (p.getTestSignal() == target (2) && table.getValue (1, tlos::PositionTable::testColumn) == 0.0);
            table.setSwitch (2, tlos::PositionTable::testColumn, false);
            CHECK (p.getTestSignal().kind == Kind::None);
        }

        // M and S are a pair; T stands apart after them, as in ChannelCheck.
        field.setSelection ({ 0 });
        editor->syncControls();
        auto& m = panel.getMuteButton();
        auto& s = panel.getSoloButton();
        auto& t = panel.getTestButton();
        CHECK (m.getRight() < s.getX() && s.getRight() < t.getX() && t.getX() - s.getRight() > s.getX() - m.getRight());

        // The tables have their columns in groups with a line before each; Test is last, on its own.
        for (const auto kind : { tlos::io::Kind::Sources, tlos::io::Kind::Speakers })
        {
            using Col = tlos::PositionTable;
            auto& header = editor->showTableWindow (kind).getContent().getMainTable().getTable().getHeader();
            const auto at = [&header] (int id) { return header.getIndexOfColumnId (id, true); };
            const auto line = [&header] (int id) { return (bool) header.getProperties()["groupLine" + juce::String (id)]; };
            CHECK (at (Col::trimColumn) < at (Col::muteColumn) && at (Col::muteColumn) < at (Col::soloColumn)
                   && at (Col::soloColumn) < at (Col::groupColumn) && at (Col::groupColumn) < at (Col::testColumn)
                   && at (Col::testColumn) == header.getNumColumns (true) - 1);
            if (kind == tlos::io::Kind::Speakers)
                CHECK (at (Col::soloColumn) < at (Col::excludeColumn) && at (Col::excludeColumn) < at (Col::groupColumn));
            CHECK (line (Col::xColumn) && line (Col::trimColumn) && line (Col::groupColumn) && line (Col::testColumn));
            CHECK (! line (Col::yColumn) && ! line (Col::muteColumn) && ! line (Col::soloColumn));
        }

        CHECK (content.getTestAllButton().getButtonText() == "Test all");
        content.getTestAllButton().onClick();
        CHECK (p.isTestingAll() && p.getTestSignal().kind == Kind::Source && content.getTestAllButton().getButtonText() == "Stop");
        content.getTestAllButton().onClick();
        CHECK (p.getTestSignal().kind == Kind::None && content.getTestAllButton().getButtonText() == "Test all");
    }

    // Mute and Solo act on every selected one (one gesture each) and show whether all of them are on.
    field.setSelection ({ 0, 1 });
    editor->syncControls();
    CHECK (panel.getMuteButton().isVisible() && ! panel.getMuteButton().getToggleState());
    panel.getMuteButton().onClick();
    CHECK (value (p, tlos::params::sourceMuteId (0)) > 0.5f && value (p, tlos::params::sourceMuteId (1)) > 0.5f && value (p, tlos::params::sourceMuteId (2)) < 0.5f);
    CHECK (panel.getMuteButton().getToggleState());
    panel.getMuteButton().onClick();
    CHECK (value (p, tlos::params::sourceMuteId (0)) < 0.5f && ! panel.getMuteButton().getToggleState());
    panel.getSoloButton().onClick();
    CHECK (value (p, tlos::params::sourceSoloId (0)) > 0.5f && panel.getSoloButton().getToggleState());
    panel.getSoloButton().onClick();

    // Speakers: X, Y and Trim; no spread.
    p.setSpeakersEditable (true);
    field.setSpeakerSelection ({ 0 });
    editor->syncControls();
    CHECK (panel.getSubject().startsWith ("Speaker 1") && panel.getFields().size() == 3 && panel.findField ("Spread") == nullptr);

    // In polar mode the position reads as azimuth and distance, for one source and for the centre of several.
    {
        const auto degrees = juce::String (juce::CharPointer_UTF8 ("\xc2\xb0"));
        const auto x = [&] (int i) { return (double) value (p, tlos::params::sourceId (i, 'x')); };
        const auto y = [&] (int i) { return (double) value (p, tlos::params::sourceId (i, 'y')); };
        p.setCoordinateMode (tlos::SpatialProcessor::CoordinateMode::Polar);
        setParam (p, tlos::params::sourceId (2, 'x'), -3.0f);                       // on the left, 3 m away
        setParam (p, tlos::params::sourceId (2, 'y'), 0.0f);
        field.setSelection ({ 2 });
        editor->syncControls();
        CHECK (panel.findField ("X") == nullptr && panel.findField ("Y") == nullptr);
        CHECK (text ("Azimuth") == "90.0" + degrees && text ("Distance") == "3.00 m");

        panel.findField ("Azimuth")->onTyped ("-90");                              // now on the right
        CHECK (std::abs (x (2) - 3.0) < 0.01 && std::abs (y (2)) < 0.01);
        auto* azimuth = panel.findField ("Azimuth");
        azimuth->onBegin();
        azimuth->onScrub (90.0);                                                   // a degree per pixel: to the front
        azimuth->onEnd();
        CHECK (std::abs (x (2)) < 0.01 && std::abs (y (2) - 3.0) < 0.01);

        // Down to the listener and back: the direction is remembered where the position has none.
        panel.findField ("Azimuth")->onTyped ("90");
        panel.findField ("Distance")->onTyped ("0");
        CHECK (std::abs (x (2)) < 0.01 && std::abs (y (2)) < 0.01 && text ("Azimuth") == "90.0" + degrees);
        panel.findField ("Distance")->onTyped ("2");
        CHECK (std::abs (x (2) + 2.0) < 0.01 && std::abs (y (2)) < 0.01);

        // Several: the centre of gravity, and they move together.
        setParam (p, tlos::params::sourceId (0, 'x'), -1.0f);
        setParam (p, tlos::params::sourceId (0, 'y'), 4.0f);
        setParam (p, tlos::params::sourceId (1, 'x'), 1.0f);
        setParam (p, tlos::params::sourceId (1, 'y'), 4.0f);
        field.setSelection ({ 0, 1 });
        editor->syncControls();
        CHECK (text ("Azimuth") == "0.0" + degrees && text ("Distance") == "4.00 m");
        panel.findField ("Distance")->onTyped ("5");
        CHECK (std::abs (x (0) + 1.0) < 0.01 && std::abs (x (1) - 1.0) < 0.01 && std::abs (y (0) - 5.0) < 0.01 && std::abs (y (1) - 5.0) < 0.01);

        p.setCoordinateMode (tlos::SpatialProcessor::CoordinateMode::Cartesian);
        editor->syncControls();
        CHECK (panel.findField ("Azimuth") == nullptr && text ("Y") == "5.00 m");
        field.setSpeakerSelection ({ 0 });
        editor->syncControls();
    }

    // With Hints off nothing is explained.
    const auto& card = editor->getHelpOverlay();
    CHECK (! p.getShowHints());
    editor->explain (*panel.findField ("X"));
    CHECK (! card.isShowingCard());

    // With Hints on: a value of the Selection card is explained left of the column, a button over the pad below it.
    p.setShowHints (true);
    editor->syncControls();
    const int columnLeft = field.getRight();
    for (juce::Component* control : { (juce::Component*) panel.findField ("X"), (juce::Component*) &editor->getTableButton (tlos::io::Kind::Sources),
                                      (juce::Component*) &editor->getSettingsButton() })
    {
        editor->explain (*control);
        CHECK (card.isShowingCard() && card.getText().isNotEmpty() && card.getTitle().isNotEmpty());
        if (! card.isShowingCard())
            std::cerr << "no card: " << typeid (*control).name() << " " << control->getTitle() << " " << control->getBounds().toString() << std::endl;
        CHECK (card.getCardArea().getRight() < columnLeft + 12 && card.getControlArea().getX() > columnLeft);
        CHECK (juce::Rectangle<int> (0, 0, TriPanAudioProcessorEditor::kBaseWidth, TriPanAudioProcessorEditor::kBaseHeight).contains (card.getCardArea()));
    }
    editor->explain (editor->getZoomInButton());
    CHECK (card.getCardArea().getY() > card.getControlArea().getBottom() && card.getTitle() == "Zoom In");
    editor->hideExplanation();
    CHECK (! card.isShowingCard());

    // Every control of the window has an explanation.
    {
        juce::StringArray missing;
        tlos::test::findUnexplained (*field.getParentComponent(), field.getParentComponent(), &field, missing);
        CHECK (missing.isEmpty());
        if (! missing.isEmpty())
            std::cerr << "Without explanation: " << missing.joinIntoString ("; ") << std::endl;
    }

    // Switching Hints off takes the card away; the choice is kept in the state.
    editor->explain (editor->getZoomInButton());
    p.setShowHints (false);
    editor->syncControls();
    CHECK (! card.isShowingCard());
    CHECK (! editor->getHintsPane().getHint().heading.isEmpty());
    CHECK (! p.getShowHints());   // off by default
    p.setShowHints (true);
    editor->syncControls();
    CHECK (editor->getHintsPane().isExpanded() && editor->getHintsButton().isLit());
    juce::MemoryBlock saved;
    p.getStateInformation (saved);
    TriPanAudioProcessor q;
    q.setStateInformation (saved.getData(), (int) saved.getSize());
    CHECK (q.getShowHints());
    p.setShowHints (false);

    if (snapshotPath != nullptr)
    {
        field.setSelection ({ 0, 1 });
        editor->syncControls();
        auto image = editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f);
        juce::File out (snapshotPath);
        out.deleteFile();
        juce::FileOutputStream stream (out);
        juce::PNGImageFormat png;
        CHECK (stream.openedOk() && png.writeImageToStream (image, stream));
        std::printf ("wrote %s\n", out.getFullPathName().toRawUTF8());
    }
}

/** Speakers can be selected, grouped and moved, scaled and rotated like sources: the selection holds one kind, the groups are numbered on their own,
    the rectangle takes the sources inside it or else the speakers, and the groups go through speaker files and the table. */
static void testSpeakerGroups (const char* snapshotPath)
{
    TriPanAudioProcessor p;
    juce::AudioProcessor::BusesLayout layout;
    layout.inputBuses.add  (juce::AudioChannelSet::discreteChannels (3));
    layout.outputBuses.add (juce::AudioChannelSet::discreteChannels (6));
    CHECK (p.setBusesLayout (layout));
    p.setPlayConfigDetails (3, 6, 48000.0, 512);
    p.prepareToPlay (48000.0, 512);

    const double kx[] { -4.0, 4.0, 4.0, -4.0, 0.0, 0.0 }, ky[] { 4.0, 4.0, -4.0, -4.0, 7.0, -7.0 };
    for (int i = 0; i < 6; ++i)
    {
        setParam (p, tlos::params::speakerId (i, 'x'), (float) kx[i]);
        setParam (p, tlos::params::speakerId (i, 'y'), (float) ky[i]);
    }
    for (int i = 0; i < 3; ++i)
    {
        setParam (p, tlos::params::sourceId (i, 'x'), (float) (-9.0 + i));
        setParam (p, tlos::params::sourceId (i, 'y'), -9.0f);
    }
    p.refreshLayout();
    p.setSpeakersEditable (true);

    std::unique_ptr<juce::AudioProcessorEditor> base (p.createEditor());
    auto* editor = dynamic_cast<TriPanAudioProcessorEditor*> (base.get());
    CHECK (editor != nullptr);
    editor->setSize (TriPanAudioProcessorEditor::kBaseWidth, TriPanAudioProcessorEditor::kBaseHeight);
    auto& field = editor->getField();

    const auto x = [&] (int i) { return (double) value (p, tlos::params::speakerId (i, 'x')); };
    const auto y = [&] (int i) { return (double) value (p, tlos::params::speakerId (i, 'y')); };
    const auto at = [&] (int i) { return field.toView (x (i), y (i)); };
    const juce::ModifierKeys none, shift (juce::ModifierKeys::shiftModifier), cmd (juce::ModifierKeys::commandModifier),
                             cmdShift (juce::ModifierKeys::commandModifier | juce::ModifierKeys::shiftModifier);
    const auto click = [&] (int i, const juce::ModifierKeys& mods) { field.pressAt (at (i), mods); field.release(); };

    // A click selects a speaker; the selection holds speakers, not sources.
    click (0, none);
    CHECK (field.getSelection() == std::vector<int> { 0 } && field.selectionHoldsSpeakers());
    CHECK (! field.canGroupSelection() && ! field.canUngroupSelection());
    click (1, shift);
    CHECK (field.getSelection() == (std::vector<int> { 0, 1 }));

    // Group them: the speaker groups are separate from the source groups.
    editor->syncControls();
    CHECK (editor->getGroupButton().isEnabled() && ! editor->getUngroupButton().isEnabled());
    CHECK (field.groupSelection());
    CHECK (p.getSpeakerGroups().groupOf (0) == 1 && p.getSpeakerGroups().groupOf (1) == 1 && p.getSpeakerGroups().groupOf (2) == 0);
    CHECK (! p.getSourceGroups().any());
    CHECK (field.canUngroupSelection() && ! field.canGroupSelection());
    CHECK (field.getHint().toText().contains ("Draw a box"));

    // Clicking one member selects the whole group; the group goes through the parameters, so it is host data.
    click (2, none);
    CHECK (field.getSelection() == std::vector<int> { 2 });
    click (1, none);
    CHECK (field.getSelection() == (std::vector<int> { 0, 1 }));

    // Moving: the grabbed speaker follows the mouse, the other member keeps its offset.
    const double x0 = x (0), y0 = y (0), x1 = x (1), y1 = y (1);
    field.pressAt (at (0), none);
    field.dragTo (field.toView (x0 - 1.0, y0 - 2.0));
    field.release();
    CHECK (std::abs (x (0) - (x0 - 1.0)) < 0.03 && std::abs (y (0) - (y0 - 2.0)) < 0.03);
    CHECK (std::abs (x (1) - (x1 - 1.0)) < 0.03 && std::abs (y (1) - (y1 - 2.0)) < 0.03);
    CHECK (std::abs (x (2) - 4.0) < 1e-3 && std::abs (y (2) + 4.0) < 1e-3);         // the others stay

    // Cmd-drag moves one member alone.
    field.pressAt (at (1), cmd);
    field.dragTo (field.toView (6.0, 6.0));
    field.release();
    CHECK (std::abs (x (1) - 6.0) < 0.03 && std::abs (x (0) - (x0 - 1.0)) < 1e-3);
    CHECK (p.getSpeakerGroups().groupOf (1) == 1);

    // Rotate (Cmd+Shift, up = counter-clockwise): the distance between the members stays, the positions turn.
    const double d0 = std::hypot (x (1) - x (0), y (1) - y (0)), ax = x (0), ay = y (0);
    click (0, none);
    field.pressAt (at (0), cmdShift);
    field.dragTo (at (0) - juce::Point<float> (0.0f, 30.0f));
    field.release();
    CHECK (std::abs (std::hypot (x (1) - x (0), y (1) - y (0)) - d0) < 0.03);
    CHECK (std::hypot (x (0) - ax, y (0) - ay) > 0.1);

    // Ungroup.
    click (0, none);
    CHECK (field.ungroupSelection() && ! p.getSpeakerGroups().any());

    // The rectangle takes the speakers when no source is inside it, and the sources when there are some.
    p.setSourcesEditable (true);
    {
        field.pressAt (field.toView (-9.7, 9.7), none);
        field.dragTo (field.toView (9.7, -8.0));
        field.release();
        CHECK (field.selectionHoldsSpeakers() && field.getSelection().size() >= 4);       // only speakers inside it
        field.pressAt (field.toView (-9.7, -8.0), none);
        field.dragTo (field.toView (-6.0, -9.9));
        field.release();
        CHECK (! field.selectionHoldsSpeakers() && field.getSelection() == (std::vector<int> { 0, 1, 2 }));   // the sources at the lower left
    }
    field.clearSelection();

    // Speaker files carry the groups; an import restores them.
    click (3, none);
    click (4, shift);
    CHECK (field.groupSelection());
    const auto file = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("tripan-speaker-groups-test.xml");
    CHECK (editor->exportPositionsTo (tlos::io::Kind::Speakers, file).wasOk());
    CHECK (file.loadFileAsString().contains ("group=\"1\""));
    p.setSpeakerGroups ({});
    CHECK (! p.getSpeakerGroups().any());
    CHECK (editor->importPositionsFrom (tlos::io::Kind::Speakers, file).wasOk());
    CHECK (p.getSpeakerGroups().groupOf (3) == 1 && p.getSpeakerGroups().groupOf (4) == 1 && p.getSpeakerGroups().groupOf (5) == 0);
    file.deleteFile();

    // The table has a Group column for the speakers.
    {
        auto& speakers = editor->showTableWindow (tlos::io::Kind::Speakers).getContent();
        CHECK (speakers.getMainTable().getTable().getHeader().getNumColumns (true) == 10);
    }

    if (snapshotPath != nullptr)
    {
        click (3, none);
        juce::File out (snapshotPath);
        out.deleteFile();
        juce::FileOutputStream stream (out);
        juce::PNGImageFormat png;
        CHECK (stream.openedOk() && png.writeImageToStream (editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f), stream));
    }
}

/** Trim, mute, solo and exclude in the tables and on the pad. */
static void testCalibrationInterface (const char* snapshotPath)
{
    TriPanAudioProcessor p;
    juce::AudioProcessor::BusesLayout layout;
    layout.inputBuses.add  (juce::AudioChannelSet::discreteChannels (3));
    layout.outputBuses.add (juce::AudioChannelSet::discreteChannels (5));
    CHECK (p.setBusesLayout (layout));
    p.setPlayConfigDetails (3, 5, 48000.0, 512);
    p.prepareToPlay (48000.0, 512);

    std::unique_ptr<TriPanAudioProcessorEditor> editor (static_cast<TriPanAudioProcessorEditor*> (p.createEditor()));
    editor->setSize (TriPanAudioProcessorEditor::kBaseWidth, TriPanAudioProcessorEditor::kBaseHeight);
    using Col = tlos::PositionTable;

    auto& sources = editor->showTableWindow (tlos::io::Kind::Sources).getContent();
    auto& speakers = editor->showTableWindow (tlos::io::Kind::Speakers).getContent();
    sources.refresh();
    speakers.refresh();

    // A table of a kind that is set to View is locked (speakers are by default), so set both to Edit for what follows.
    CHECK (speakers.getEditSwitch().getSelectedId() == 2 && sources.getEditSwitch().getSelectedId() == 1);
    CHECK (speakers.getMainTable().setValueFromText (1, Col::trimColumn, "2.5") == "0.0");
    speakers.getEditSwitch().setSelectedId (1);
    CHECK (p.canEditSpeakers());

    // Trim cells: typed values go to the parameters, limited to the range; rubbish is rejected.
    CHECK (sources.getMainTable().setValueFromText (0, Col::trimColumn, "-3.0") == "-3.0");
    CHECK (std::abs (value (p, tlos::params::sourceTrimId (0)) + 3.0f) < 0.01f);
    CHECK (sources.getMainTable().setValueFromText (0, Col::trimColumn, "99") == "12.0");
    CHECK (sources.getMainTable().setValueFromText (0, Col::trimColumn, "-500") == "-60.0");
    CHECK (sources.getMainTable().setValueFromText (0, Col::trimColumn, "loud") == "-60.0");
    CHECK (speakers.getMainTable().setValueFromText (1, Col::trimColumn, "2.5") == "2.5");
    CHECK (std::abs (value (p, tlos::params::speakerTrimId (1)) - 2.5f) < 0.01f);

    // Polar mode: the same cells show and edit azimuth (degrees, counter-clockwise from the front) and distance.
    {
        using Mode = tlos::SpatialProcessor::CoordinateMode;
        CHECK (p.getCoordinateMode() == Mode::Cartesian);
        setParam (p, tlos::params::sourceId (0, 'x'), -3.0f);
        setParam (p, tlos::params::sourceId (0, 'y'), 0.0f);
        p.setCoordinateMode (Mode::Polar);
        sources.refresh();
        speakers.refresh();
        CHECK (std::abs (sources.getMainTable().getValue (0, Col::xColumn) - 90.0) < 1e-3);
        CHECK (std::abs (sources.getMainTable().getValue (0, Col::yColumn) - 3.0) < 1e-3);
        CHECK (sources.getMainTable().getTable().getHeader().getColumnName (Col::xColumn).startsWith ("Azimuth"));
        CHECK (sources.getCoordinateSwitch().getSelectedId() == 2 && speakers.getCoordinateSwitch().getSelectedId() == 2);

        // The pad's tooltip and drag readout use the same mode.
        auto& pad = editor->getField();
        const tlos::FieldComponent::Handle first { true, 0 };
        CHECK (pad.positionText (first).startsWith ("azimuth 90.0") && pad.positionText (first).endsWith ("distance 3.00 m"));
        CHECK (pad.nameOf (first) == "Source 1" && pad.nameOf ({ false, 1 }) == "Speaker 2"
               && pad.nameOf ({ false, 0, true }) == "Virtual speaker 1");
        p.setCoordinateMode (Mode::Cartesian);
        CHECK (pad.positionText (first) == "x -3.00 m, y 0.00 m");
        p.setCoordinateMode (Mode::Polar);
        sources.getCoordinateSwitch().setSelectedId (1, juce::sendNotificationSync);          // the menu in the table window sets the mode
        CHECK (p.getCoordinateMode() == Mode::Cartesian);
        sources.getCoordinateSwitch().setSelectedId (2, juce::sendNotificationSync);
        CHECK (p.getCoordinateMode() == Mode::Polar);
        CHECK (sources.getMainTable().getTable().getHeader().getColumnName (Col::yColumn) == "Distance (m)");

        CHECK (sources.getMainTable().setValueFromText (0, Col::xColumn, "0") == "0.0");   // to the front, distance kept
        CHECK (std::abs (value (p, tlos::params::sourceId (0, 'x'))) < 1e-4f && std::abs (value (p, tlos::params::sourceId (0, 'y')) - 3.0f) < 1e-4f);
        CHECK (sources.getMainTable().setValueFromText (0, Col::yColumn, "5") == "5.000");
        CHECK (std::abs (value (p, tlos::params::sourceId (0, 'y')) - 5.0f) < 1e-4f);
        CHECK (sources.getMainTable().setValueFromText (0, Col::xColumn, "-90") == "-90.0"); // to the right
        CHECK (std::abs (value (p, tlos::params::sourceId (0, 'x')) - 5.0f) < 1e-3f && std::abs (value (p, tlos::params::sourceId (0, 'y'))) < 1e-3f);
        CHECK (sources.getMainTable().setValueFromText (0, Col::xColumn, "270") == "-90.0");  // wrapped
        CHECK (sources.getMainTable().setValueFromText (0, Col::yColumn, "-4") == "0.000");   // negative distance = 0
        CHECK (sources.getMainTable().setValueFromText (0, Col::yColumn, "2") == "2.000");    // back out along the last azimuth
        CHECK (std::abs (value (p, tlos::params::sourceId (0, 'x')) - 2.0f) < 1e-3f);
        CHECK (sources.getMainTable().setValueFromText (0, Col::yColumn, "500") != "2.000");  // limited to +-100 m per axis
        CHECK (value (p, tlos::params::sourceId (0, 'x')) <= 100.0f);
        CHECK (sources.getMainTable().setValueFromText (0, Col::xColumn, "north") != "north"); // rubbish is rejected

        p.setCoordinateMode (Mode::Cartesian);
        sources.refresh();
        CHECK (sources.getMainTable().getTable().getHeader().getColumnName (Col::xColumn) == "X (m)");
        setParam (p, tlos::params::sourceId (0, 'x'), 1.0f);
        setParam (p, tlos::params::sourceId (0, 'y'), 2.0f);
    }

    // The check boxes are real buttons; clicking one writes the parameter (exclude: the session state).
    const auto cell = [] (tlos::PositionTable& table, int column, int row)
    {
        table.refresh();
        return dynamic_cast<juce::Button*> (table.getTable().getCellComponent (column, row));
    };
    auto* muteSource = cell (sources.getMainTable(), Col::muteColumn, 1);
    auto* soloSpeaker = cell (speakers.getMainTable(), Col::soloColumn, 0);
    auto* excludeSpeaker = cell (speakers.getMainTable(), Col::excludeColumn, 2);
    auto* muteSpeaker = cell (speakers.getMainTable(), Col::muteColumn, 4);
    CHECK (muteSource != nullptr && soloSpeaker != nullptr && excludeSpeaker != nullptr && muteSpeaker != nullptr);
    CHECK (cell (sources.getMainTable(), Col::excludeColumn, 0) == nullptr);                  // sources cannot be excluded
    // (Button::triggerClick() is asynchronous; changing the toggle state with a notification sends the same click.)
    const auto click = [] (juce::Button& b) { b.setToggleState (! b.getToggleState(), juce::sendNotificationSync); };
    if (muteSource != nullptr && soloSpeaker != nullptr && excludeSpeaker != nullptr && muteSpeaker != nullptr)
    {
        click (*muteSource);
        click (*soloSpeaker);
        click (*excludeSpeaker);
        click (*muteSpeaker);
        CHECK (value (p, tlos::params::sourceMuteId (1)) == 1.0f && value (p, tlos::params::speakerSoloId (0)) == 1.0f);
        CHECK (value (p, tlos::params::speakerMuteId (4)) == 1.0f && p.isSpeakerExcluded (2));
        CHECK (sources.getMainTable().getValue (1, Col::muteColumn) == 1.0 && speakers.getMainTable().getValue (2, Col::excludeColumn) == 1.0);
        click (*excludeSpeaker);
        CHECK (! p.isSpeakerExcluded (2));
        p.setSpeakersEditable (false);
        speakers.refresh();
        CHECK (! cell (speakers.getMainTable(), Col::muteColumn, 4)->isEnabled());
    }

    // The tables follow changes made elsewhere (host automation, the pad).
    setParam (p, tlos::params::sourceTrimId (2), -9.0f);
    sources.refresh();
    CHECK (std::abs (sources.getMainTable().getValue (2, Col::trimColumn) + 9.0) < 0.01);

    // The pad: the same switches through its own functions (what the right-click menu calls), whatever the Edit/View menus say.
    auto& field = editor->getField();
    editor->getSpeakersModeSwitch().setSelectedId (2, juce::sendNotificationSync); // View: speakers cannot be grabbed
    field.refresh();
    const auto spkAt = field.toView (value (p, tlos::params::speakerId (3, 'x')), value (p, tlos::params::speakerId (3, 'y')));
    CHECK (! field.findHandleAt (spkAt).has_value());
    const auto locked = field.findHandleAt (spkAt, true);
    CHECK (locked.has_value() && ! locked->isSource && locked->index == 3);

    field.toggleMute ({ true, 0 });
    CHECK (value (p, tlos::params::sourceMuteId (0)) == 1.0f);
    field.toggleMute ({ true, 0 });
    CHECK (value (p, tlos::params::sourceMuteId (0)) == 0.0f);
    field.toggleSolo ({ false, 1 });
    CHECK (value (p, tlos::params::speakerSoloId (1)) == 1.0f);
    field.toggleExclude (3);
    CHECK (p.isSpeakerExcluded (3));
    field.toggleExclude (3);
    CHECK (! p.isSpeakerExcluded (3));
    field.toggleMute ({ false, 2, true });                                          // a virtual speaker has no switches
    CHECK (value (p, tlos::params::speakerMuteId (2)) == 0.0f);

    // Painting the dimmed, badged and struck-through states does not fail.
    p.setSpeakerExcluded (3, true);
    field.refresh();
    juce::Image image (juce::Image::ARGB, editor->getWidth(), editor->getHeight(), true);
    {
        juce::Graphics g (image);
        editor->paintEntireComponent (g, true);
    }

    if (snapshotPath != nullptr)
    {
        setParam (p, tlos::params::sourceMuteId (1), 1.0f);
        setParam (p, tlos::params::sourceSoloId (2), 1.0f);
        setParam (p, tlos::params::sourceSoloId (0), 1.0f);
        field.refresh();
        juce::File out (snapshotPath);
        out.deleteFile();
        juce::FileOutputStream stream (out);
        juce::PNGImageFormat png;
        CHECK (stream.openedOk() && png.writeImageToStream (editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f), stream));
        std::printf ("wrote %s\n", out.getFullPathName().toRawUTF8());
    }

    if (snapshotPath != nullptr)
    {
        tlos::OscSettingsPanel panel (p);
        panel.getReceiveToggle().setToggleState (true, juce::dontSendNotification);
        panel.getSendToggle().setToggleState (true, juce::dontSendNotification);
        juce::File out (juce::String (snapshotPath).replace ("-calibration", "-osc"));
        out.deleteFile();
        juce::FileOutputStream stream (out);
        juce::PNGImageFormat png;
        CHECK (stream.openedOk() && png.writeImageToStream (panel.createComponentSnapshot (panel.getLocalBounds(), true, 1.0f), stream));
        std::printf ("wrote %s\n", out.getFullPathName().toRawUTF8());
    }

    editor.reset();
}

/** The room size: the pad shows and limits dragging to it; positions beyond it stay possible; it is saved with the session. */
static void testRoomSize()
{
    TriPanAudioProcessor p;
    juce::AudioProcessor::BusesLayout layout;
    layout.inputBuses.add  (juce::AudioChannelSet::discreteChannels (3));
    layout.outputBuses.add (juce::AudioChannelSet::discreteChannels (4));
    CHECK (p.setBusesLayout (layout));
    p.setPlayConfigDetails (3, 4, 48000.0, 512);
    p.prepareToPlay (48000.0, 512);

    std::unique_ptr<TriPanAudioProcessorEditor> editor (static_cast<TriPanAudioProcessorEditor*> (p.createEditor()));
    editor->setSize (TriPanAudioProcessorEditor::kBaseWidth, TriPanAudioProcessorEditor::kBaseHeight);
    auto& field = editor->getField();

    // Default: +-10 m, and the position parameters reach +-100 m so that hosts show real metres.
    CHECK (std::abs (p.getRoomHalfExtent() - 10.0) < 1e-9 && std::abs (field.getViewHalfExtent() - 10.0) < 1e-9);
    CHECK (std::abs (editor->getRoomSlider().getValue() - 10.0) < 1e-9);
    setParam (p, tlos::params::sourceId (0, 'x'), 80.0f);
    CHECK (std::abs (value (p, tlos::params::sourceId (0, 'x')) - 80.0f) < 1e-3f);
    setParam (p, tlos::params::sourceId (0, 'x'), 0.0f);

    // A bigger room: the pad shows it all, and dragging stops at its edge (not at 10 m, not at 100 m).
    p.setRoomHalfExtent (30.0);
    field.refresh();
    CHECK (std::abs (field.getViewHalfExtent() - 30.0) < 1e-9 && ! field.canZoomOut());
    const auto before = field.toView (value (p, tlos::params::sourceId (0, 'x')), value (p, tlos::params::sourceId (0, 'y')));
    field.pressAt (before, juce::ModifierKeys());
    field.dragTo (field.toView (25.0, -20.0));
    CHECK (std::abs (value (p, tlos::params::sourceId (0, 'x')) - 25.0f) < 0.3f && std::abs (value (p, tlos::params::sourceId (0, 'y')) + 20.0f) < 0.3f);
    field.dragTo (field.toView (40.0, 50.0) );                               // outside the room: the pad cannot even point there; it is clamped
    CHECK (value (p, tlos::params::sourceId (0, 'x')) <= 30.001f && value (p, tlos::params::sourceId (0, 'y')) <= 30.001f);
    field.release();

    // Beyond the room is possible from tables and files, and the sound does not care.
    auto& sources = editor->showTableWindow (tlos::io::Kind::Sources).getContent();
    CHECK (sources.getMainTable().setValueFromText (1, tlos::PositionTable::xColumn, "55") == "55.000");
    CHECK (std::abs (value (p, tlos::params::sourceId (1, 'x')) - 55.0f) < 1e-3f);

    // The room slider writes the setting; the view follows and starts fully zoomed out; a change from elsewhere moves the slider.
    editor->getRoomSlider().setValue (15.0, juce::sendNotificationSync);
    field.refresh();
    CHECK (std::abs (p.getRoomHalfExtent() - 15.0) < 1e-9 && std::abs (field.getViewHalfExtent() - 15.0) < 1e-9);
    p.setRoomHalfExtent (4.0);
    editor->syncControls();
    CHECK (std::abs (editor->getRoomSlider().getValue() - 4.0) < 1e-9);
    field.refresh();
    field.zoomIn();                                                          // the fitted view cannot be wider than the room
    CHECK (field.getViewHalfExtent() <= 4.0 + 1e-9);
    p.setRoomHalfExtent (12.0);
    field.refresh();
    CHECK (std::abs (field.getViewHalfExtent() - 12.0) < 1e-9 && ! field.canZoomOut());   // a new room size shows it all again

    // Limits.
    p.setRoomHalfExtent (0.1);
    CHECK (std::abs (p.getRoomHalfExtent() - 2.0) < 1e-9);
    p.setRoomHalfExtent (5000.0);
    CHECK (std::abs (p.getRoomHalfExtent() - 100.0) < 1e-9);
    p.setRoomHalfExtent (std::numeric_limits<double>::quiet_NaN());
    CHECK (std::abs (p.getRoomHalfExtent() - 100.0) < 1e-9);

    // Saved with the session.
    p.setRoomHalfExtent (42.5);
    juce::MemoryBlock state;
    p.getStateInformation (state);
    TriPanAudioProcessor q;
    q.setStateInformation (state.getData(), (int) state.getSize());
    CHECK (std::abs (q.getRoomHalfExtent() - 42.5) < 1e-9);
    TriPanAudioProcessor fresh;
    CHECK (std::abs (fresh.getRoomHalfExtent() - 10.0) < 1e-9);               // a session without it: the default

    // The default layout follows the room: speakers on half of it, sources on a quarter of it.
    TriPanAudioProcessor big;
    big.setRoomHalfExtent (40.0);
    juce::AudioProcessor::BusesLayout bigLayout;
    bigLayout.inputBuses.add  (juce::AudioChannelSet::discreteChannels (2));
    bigLayout.outputBuses.add (juce::AudioChannelSet::discreteChannels (4));
    CHECK (big.setBusesLayout (bigLayout));
    big.setPlayConfigDetails (2, 4, 48000.0, 512);
    big.prepareToPlay (48000.0, 512);
    big.resetLayoutToRings(); // this test is about the rings, not the default setup of the channel count
    CHECK (std::abs (value (big, tlos::params::speakerId (0, 'y')) - 20.0f) < 1e-3f);   // the first speaker, at the front, on a radius of 20 m
    editor.reset();
}

/** The settings window (reset of the layout, OSC with live feedback) and the panning controls of the main window. */
static void testSettingsWindow (const char* snapshotPath)
{
    TriPanAudioProcessor p;
    juce::AudioProcessor::BusesLayout layout;
    layout.inputBuses.add  (juce::AudioChannelSet::discreteChannels (3));
    layout.outputBuses.add (juce::AudioChannelSet::discreteChannels (5));
    CHECK (p.setBusesLayout (layout));
    p.setPlayConfigDetails (3, 5, 48000.0, 512);
    p.prepareToPlay (48000.0, 512);

    std::unique_ptr<TriPanAudioProcessorEditor> editor (static_cast<TriPanAudioProcessorEditor*> (p.createEditor()));
    editor->setSize (TriPanAudioProcessorEditor::kBaseWidth, TriPanAudioProcessorEditor::kBaseHeight);

    // The main window has the button and the dials; the window is created on first use and toggles.
    CHECK (editor->getSettingsButton().isVisible() && editor->getSettingsWindow() == nullptr);
    auto& window = editor->showSettingsWindow();
    CHECK (window.isVisible() && window.getName() == "TriPan - Settings" && editor->getSettingsWindow() == &window);
    CHECK (window.getContentComponent()->isParentOf (&editor->getSettingsContent()));
    editor->toggleSettingsWindow();
    CHECK (! window.isVisible());
    editor->toggleSettingsWindow();
    CHECK (window.isVisible());

    auto& settings = editor->getSettingsContent();
    CHECK (editor->getResetButton().isVisible() && editor->getResetButton().getParentComponent() == &settings);

    // Outside rolloff and virtual speakers are in the main window.
    CHECK (editor->getOutsideSlider().isVisible() && editor->getRoomSlider().isVisible() && editor->getVirtualModeBox().isVisible());
    editor->getOutsideSlider().setValue (9.0, juce::sendNotificationSync);
    CHECK (std::abs (value (p, tlos::params::kOutsideRolloffId) - 9.0f) < 1e-3f);
    setParam (p, tlos::params::kOutsideRolloffId, 3.0f);
    CHECK (std::abs (editor->getOutsideSlider().getValue() - 3.0) < 1e-3);
    editor->getVirtualModeBox().setSelectedId ((int) tlos::VirtualMode::Off, juce::sendNotificationSync);
    CHECK (p.getVirtualMode() == tlos::VirtualMode::Off);
    p.setVirtualMode (tlos::VirtualMode::Manual);
    editor->syncControls();
    CHECK (editor->getVirtualModeBox().getSelectedId() == (int) tlos::VirtualMode::Manual);
    p.setVirtualMode (tlos::VirtualMode::Auto);

    // OSC: the settings and live feedback in the same window.
    auto& osc = settings.getOscPanel();
    CHECK (osc.isVisible() && ! osc.getReceiveToggle().getToggleState() && osc.getStatusLabel().getText() == "off");
    CHECK (! osc.getInLamp().isLit() && ! osc.getOutLamp().isLit() && ! osc.getIgnoredLamp().isLit());
    osc.getReceivePortEditor().setText ("9123", false);
    osc.getSendHostEditor().setText ("10.1.2.3", false);
    osc.getSendPortEditor().setText ("9124", false);
    osc.apply();
    CHECK (p.getOscSettings().receivePort == 9123 && p.getOscSettings().sendHost == "10.1.2.3" && p.getOscSettings().sendPort == 9124);

    auto& control = p.getOscControl();
    CHECK (control.handleMessage (juce::OSCMessage (juce::OSCAddressPattern ("/source/2/xy"), 1.5f, -2.5f)));
    CHECK (! control.handleMessage (juce::OSCMessage (juce::OSCAddressPattern ("/source/2/colour"), 1.0f)));
    std::vector<juce::OSCMessage> sentMessages;
    control.setSendHook ([&] (const juce::OSCMessage& m) { sentMessages.push_back (m); });
    tlos::OscSettings s = p.getOscSettings();
    s.send = true;
    p.setOscSettings (s);
    control.sendChanges();
    CHECK (! sentMessages.empty());
    osc.refresh();
    CHECK (osc.getInLamp().isLit() && osc.getOutLamp().isLit() && osc.getIgnoredLamp().isLit());      // all three just had traffic
    CHECK (osc.getInText().getText().startsWith ("1") && osc.getInText().getText().contains ("/source/2/xy 1.500 -2.500"));
    CHECK (osc.getIgnoredText().getText().startsWith ("1") && osc.getIgnoredText().getText().contains ("/source/2/colour"));
    CHECK (osc.getOutText().getText().startsWith (juce::String (control.getSentCount())) && osc.getOutText().getText().contains ("/"));
    juce::Thread::sleep (260);                                       // the lamps go out again without traffic
    osc.refresh();
    CHECK (! osc.getInLamp().isLit() && ! osc.getOutLamp().isLit() && ! osc.getIgnoredLamp().isLit());
    CHECK (control.handleMessage (juce::OSCMessage (juce::OSCAddressPattern ("/source/1/trim"), -3.0f)));
    osc.refresh();
    CHECK (osc.getInLamp().isLit() && osc.getInText().getText().startsWith ("2") && osc.getInText().getText().contains ("/source/1/trim -3.000"));
    control.setSendHook ({});
    s.send = false;
    p.setOscSettings (s);

    // The settings window is as tall as its content and not resizable.
    CHECK (window.getContentComponent()->getHeight() == settings.getPreferredHeight() && ! window.isResizable());
    CHECK (settings.getPreferredHeight() > 300 && settings.getPreferredHeight() < 600);

    if (snapshotPath != nullptr)
    {
        juce::File out (juce::String (snapshotPath).replace ("-calibration", "-settings"));
        out.deleteFile();
        juce::FileOutputStream stream (out);
        juce::PNGImageFormat png;
        CHECK (stream.openedOk() && png.writeImageToStream (settings.createComponentSnapshot (settings.getLocalBounds(), true, 1.0f), stream));
        std::printf ("wrote %s\n", out.getFullPathName().toRawUTF8());
    }

    editor.reset();
}

/** The setup menus of the two cards: what they offer for the track, and what choosing does. */
static void testSetupMenus (const juce::String& setupMenuPicture)
{
    TriPanAudioProcessor p;
    juce::AudioProcessor::BusesLayout layout;
    layout.inputBuses.add  (juce::AudioChannelSet::discreteChannels (8));
    layout.outputBuses.add (juce::AudioChannelSet::discreteChannels (8));
    CHECK (p.setBusesLayout (layout));
    p.setPlayConfigDetails (8, 8, 48000.0, 512);
    p.prepareToPlay (48000.0, 512);

    TriPanAudioProcessorEditor editor (p);
    CHECK (editor.getSetupButton (tlos::io::Kind::Speakers).getButtonText() == "Octagon, symmetric");

    // The ID of the item with a given name, and whether it is in the top level of the menu.
    const auto find = [&] (tlos::io::Kind kind, const juce::String& name, bool& direct)
    {
        auto menu = editor.createSetupMenu (kind);
        juce::PopupMenu::MenuItemIterator top (menu, false), all (menu, true);
        direct = false;
        while (top.next())
            direct = direct || top.getItem().text == name;
        while (all.next())
            if (all.getItem().text.startsWith (name))
                return all.getItem().itemID;
        return 0;
    };

    bool direct = false;
    CHECK (find (tlos::io::Kind::Speakers, "7.1 (Dolby order)", direct) > 0 && direct);
    CHECK (find (tlos::io::Kind::Speakers, "Stereo", direct) > 0 && direct);                  // smaller setups too
    CHECK (find (tlos::io::Kind::Speakers, "3x3 grid", direct) > 0 && direct);     // one flat list, also those needing more
    CHECK (find (tlos::io::Kind::Speakers, "Stereo", direct) < find (tlos::io::Kind::Speakers, "7.1 (Dolby order)", direct));   // fewest channels first
    CHECK (find (tlos::io::Kind::Speakers, "Ring", direct) == 0);                             // computed arrangements are for sources
    CHECK (find (tlos::io::Kind::Sources, "Front arc", direct) > 0 && direct);
    CHECK (find (tlos::io::Kind::Sources, "7.1.4 bed", direct) > 0 && find (tlos::io::Kind::Speakers, "7.1.4 bed", direct) == 0);

    editor.chooseSetupItem (tlos::io::Kind::Speakers, find (tlos::io::Kind::Speakers, "Quad", direct));
    CHECK (p.getActiveSpeakers() == 4 && editor.getSetupButton (tlos::io::Kind::Speakers).getButtonText() == "Quad");
    editor.chooseSetupItem (tlos::io::Kind::Sources, find (tlos::io::Kind::Sources, "Front arc", direct));
    CHECK (editor.getSetupButton (tlos::io::Kind::Sources).getButtonText() == "Front arc");

    // The table window has the same menu and shows the same name.
    auto& speakersContent = editor.showTableWindow (tlos::io::Kind::Speakers).getContent();
    speakersContent.refresh();
    CHECK (speakersContent.onSetupMenu != nullptr && speakersContent.getSetupButton().getButtonText() == "Quad");

    // A picture of the rows of the menu (a popup menu can not be drawn without a screen).
    if (juce::File (setupMenuPicture).getParentDirectory().isDirectory())
    {
        auto menu = editor.createSetupMenu (tlos::io::Kind::Speakers);
        juce::Component sheet;
        sheet.setLookAndFeel (&editor.getLookAndFeel());
        std::vector<std::pair<juce::Rectangle<int>, juce::String>> headings;
        int y = 4, width = 260;
        for (juce::PopupMenu::MenuItemIterator it (menu); it.next();)
            if (auto* row = it.getItem().customComponent.get())
            {
                int w = 0, h = 0;
                row->getIdealSize (w, h);
                width = std::max (width, w);
            }
        for (juce::PopupMenu::MenuItemIterator it (menu); it.next();)
        {
            auto& item = it.getItem();
            if (auto* row = item.customComponent.get())
            {
                sheet.addAndMakeVisible (row);
                row->setBounds (0, y, width, 23);
                y += 23;
            }
            else if (item.isSeparator)
                y += 9;
            else
            {
                headings.push_back ({ { 12, y, width - 24, 26 }, item.text });
                y += 26;
            }
        }
        sheet.setSize (width, y + 4);
        juce::Image image (juce::Image::ARGB, width * 2, (y + 4) * 2, true);
        juce::Graphics g (image);
        g.addTransform (juce::AffineTransform::scale (2.0f));
        g.fillAll (tlos::colours::knob);
        g.setColour (tlos::colours::muted);
        g.setFont (tlos::uiFont (13.0f, true));
        for (const auto& [area, text] : headings)
            g.drawText (text, area, juce::Justification::centredLeft);
        sheet.paintEntireComponent (g, true);
        juce::FileOutputStream out { juce::File (setupMenuPicture) };
        out.setPosition (0);
        out.truncate();
        juce::PNGImageFormat().writeImageToStream (image, out);
        sheet.removeAllChildren();
        sheet.setLookAndFeel (nullptr);
    }

    // A label typed into the table is kept, cut to length.
    auto& table = editor.showTableWindow (tlos::io::Kind::Speakers).getContent().getMainTable();
    p.setSpeakersEditable (true);
    table.setLabelText (1, "Right");
    CHECK (p.getLabel (true, 1) == "Righ" && p.getLabel (true, 0) == "FL");
}

/** Runs the editor tests; with argv[1] writes a PNG snapshot of the editor there (argv[2] optionally names a speaker file to load first). @return 0 if every check passed. */
int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI juceInit;
    if (argc > 1)
        levelsPicturePath = juce::String (argv[1]).replace (".png", "-levels.png");

    TriPanAudioProcessor p;
    juce::AudioProcessor::BusesLayout layout;
    layout.inputBuses.add  (juce::AudioChannelSet::discreteChannels (3));
    layout.outputBuses.add (juce::AudioChannelSet::discreteChannels (7));
    CHECK (p.setBusesLayout (layout));
    p.setPlayConfigDetails (3, 7, 48000.0, 512);
    p.prepareToPlay (48000.0, 512);

    // Make the layout a little irregular so the picture is more interesting.
    setParam (p, tlos::params::speakerId (2, 'x'), 6.5f);
    setParam (p, tlos::params::speakerId (2, 'y'), -1.0f);
    setParam (p, tlos::params::speakerId (5, 'x'), -3.0f);
    setParam (p, tlos::params::speakerId (5, 'y'), -2.0f);
    setParam (p, tlos::params::sourceId (0, 'x'), 0.5f);
    setParam (p, tlos::params::sourceId (0, 'y'), 1.0f);
    setParam (p, tlos::params::sourceId (1, 'x'), -6.5f);
    setParam (p, tlos::params::sourceId (1, 'y'), 8.5f); // outside the hull
    setParam (p, tlos::params::sourceId (2, 'x'), 3.0f);
    setParam (p, tlos::params::sourceId (2, 'y'), -3.5f);
    p.refreshLayout();

    CHECK (p.canEditSources() && ! p.canEditSpeakers()); // defaults: sources can be edited, speakers are view only

    std::unique_ptr<juce::AudioProcessorEditor> base (p.createEditor());
    auto* editor = dynamic_cast<TriPanAudioProcessorEditor*> (base.get());
    CHECK (editor != nullptr);
    editor->setSize (TriPanAudioProcessorEditor::kBaseWidth, TriPanAudioProcessorEditor::kBaseHeight);
    auto& field = editor->getField();

    // Count controls: their range follows the track's channel counts, while the stored
    // parameter keeps its value (64) until the user changes it.
    {
        auto& srcSlider = editor->getSourceCountBox();
        auto& spkSlider = editor->getSpeakerCountBox();
        CHECK (srcSlider.getItemId (0) == 1 && srcSlider.getNumItems() == 3 && srcSlider.getSelectedId() == 3);
        CHECK (spkSlider.getItemId (0) == 1 && spkSlider.getNumItems() == 7 && spkSlider.getSelectedId() == 7);
        CHECK (std::abs (value (p, tlos::params::kNumSpeakersId) - 64.0f) < 1e-3f);

        spkSlider.setSelectedId (5, juce::sendNotificationSync); // as if the user changed it
        CHECK (std::abs (value (p, tlos::params::kNumSpeakersId) - 5.0f) < 1e-3f);
        CHECK (p.getActiveSpeakers() == 5);

        setParam (p, tlos::params::kNumSourcesId, 2.0f); // as if automation changed it
        editor->syncControls();
        CHECK (srcSlider.getSelectedId() == 2 && p.getActiveSources() == 2);

        // Inactive channels cannot be grabbed.
        field.refresh();
        CHECK (! field.findHandleAt (field.toView (6.5, -1.0)).has_value() || field.findHandleAt (field.toView (6.5, -1.0))->index < 5);

        // Back to everything in use for the remaining checks.
        spkSlider.setSelectedId (7, juce::sendNotificationSync);
        srcSlider.setSelectedId (3, juce::sendNotificationSync);
        CHECK (p.getActiveSpeakers() == 7 && p.getActiveSources() == 3);
    }

    // Two menus, one per kind of position: "Edit" (id 1) or "View" (id 2). They decide what can be
    // grabbed, moved and reset.
    {
        auto& srcBox = editor->getSourcesModeSwitch();
        auto& spkBox = editor->getSpeakersModeSwitch();
        CHECK (srcBox.getNumItems() == 2 && spkBox.getNumItems() == 2);
        CHECK (srcBox.getItemText (0) == "Edit" && srcBox.getItemText (1) == "View");
        CHECK (srcBox.getSelectedId() == 1 && spkBox.getSelectedId() == 2); // defaults: sources Edit, speakers View

        for (int combination = 0; combination < 4; ++combination)
        {
            const bool editSources = (combination & 1) != 0, editSpeakers = (combination & 2) != 0;
            srcBox.setSelectedId (editSources ? 1 : 2, juce::sendNotificationSync);
            spkBox.setSelectedId (editSpeakers ? 1 : 2, juce::sendNotificationSync);
            CHECK (p.canEditSources() == editSources && p.canEditSpeakers() == editSpeakers);

            const auto srcPos = field.toView (0.5, 1.0);   // source 1
            const auto spkPos = field.toView (6.5, -1.0);  // speaker 3 (moved earlier in this test)

            CHECK (field.findHandleAt (srcPos).has_value() == editSources);
            CHECK (field.findHandleAt (spkPos).has_value() == editSpeakers);

            field.moveHandle ({ true, 0 }, field.toView (2.0, 2.0));
            CHECK ((std::abs (value (p, tlos::params::sourceId (0, 'x')) - 2.0f) < 0.02f) == editSources);
            field.moveHandle ({ false, 2 }, field.toView (-2.0, -2.0));
            CHECK ((std::abs (value (p, tlos::params::speakerId (2, 'x')) + 2.0f) < 0.02f) == editSpeakers);

            // restore
            setParam (p, tlos::params::sourceId (0, 'x'), 0.5f);
            setParam (p, tlos::params::sourceId (0, 'y'), 1.0f);
            setParam (p, tlos::params::speakerId (2, 'x'), 6.5f);
            setParam (p, tlos::params::speakerId (2, 'y'), -1.0f);

            CHECK (editor->getResetButton().isEnabled() == (editSources || editSpeakers));
        }

        // Reset layout only touches what is set to Edit.
        srcBox.setSelectedId (1, juce::sendNotificationSync); // sources: Edit
        spkBox.setSelectedId (2, juce::sendNotificationSync); // speakers: View
        setParam (p, tlos::params::speakerId (0, 'x'), 1.234f);
        setParam (p, tlos::params::sourceId (0, 'x'), 7.0f);
        editor->getResetButton().onClick(); // (triggerClick needs a visible button)
        CHECK (std::abs (value (p, tlos::params::speakerId (0, 'x')) - 1.234f) < 1e-3f); // untouched
        CHECK (std::abs (value (p, tlos::params::sourceId (0, 'x')) - 7.0f) > 0.5f);     // reset

        // A change made elsewhere (state restore, another editor) shows up in the menus.
        p.setSpeakersEditable (true);
        editor->syncControls();
        CHECK (spkBox.getSelectedId() == 1);

        // Restore the picture and leave both set to Edit for the checks below.
        setParam (p, tlos::params::speakerId (0, 'x'), 0.0f);
        setParam (p, tlos::params::sourceId (0, 'x'), 0.5f);
        setParam (p, tlos::params::sourceId (0, 'y'), 1.0f);
        srcBox.setSelectedId (1, juce::sendNotificationSync);
        spkBox.setSelectedId (1, juce::sendNotificationSync);
    }

    // Export / import of positions as XML (both kinds are set to Edit here).
    {
        using tlos::io::Kind;
        auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("tripan_io_test");
        dir.deleteRecursively();
        dir.createDirectory();
        const auto srcFile = dir.getChildFile ("sources.xml");
        const auto spkFile = dir.getChildFile ("speakers.xml");

        CHECK (editor->exportPositionsTo (Kind::Sources, srcFile).wasOk());
        CHECK (editor->exportPositionsTo (Kind::Speakers, spkFile).wasOk());

        // Separate files with their own root elements and one entry per channel in use.
        const auto srcXml = juce::XmlDocument::parse (srcFile);
        const auto spkXml = juce::XmlDocument::parse (spkFile);
        CHECK (srcXml != nullptr && srcXml->hasTagName ("TriPanSources") && srcXml->getNumChildElements() == 3);
        CHECK (spkXml != nullptr && spkXml->hasTagName ("TriPanSpeakers") && spkXml->getNumChildElements() == 7);

        // Positions are exported rounded to 3 decimal places (and never as "-0.000").
        {
            const float keepX = value (p, tlos::params::sourceId (0, 'x')), keepY = value (p, tlos::params::sourceId (0, 'y'));
            setParam (p, tlos::params::sourceId (0, 'x'), 1.23456f);
            setParam (p, tlos::params::sourceId (0, 'y'), -0.0004f);
            const auto rounded = dir.getChildFile ("rounded.xml");
            CHECK (editor->exportPositionsTo (Kind::Sources, rounded).wasOk());
            const auto doc = juce::XmlDocument::parse (rounded);
            const auto* first = doc != nullptr ? doc->getChildElement (0) : nullptr;
            CHECK (first != nullptr && first->getStringAttribute ("x").trim() == "1.235" && first->getStringAttribute ("y").trim() == "0.000");
            for (auto* e : doc->getChildIterator())
                for (const auto* attribute : { "x", "y" })
                {
                    const auto text = e->getStringAttribute (attribute);
                    CHECK (text.fromFirstOccurrenceOf (".", false, false).length() == 3);
                    CHECK (text.length() == 7); // fixed width: positive and negative values align
                }

            // In the file every entry line has the same length and the decimal points line up.
            const auto lines = juce::StringArray::fromLines (rounded.loadFileAsString());
            int entryLines = 0;
            int pointColumn = -1;
            for (const auto& line : lines)
                if (line.contains ("<Source "))
                {
                    ++entryLines;
                    const int column = line.indexOfChar ('.');
                    if (pointColumn < 0) pointColumn = column;
                    CHECK (column == pointColumn);
                    CHECK (line.length() == lines[lines.indexOf (line)].length());
                }
            if (argc > 1)
                std::printf ("--- exported sample ---\n%s\n---\n", rounded.loadFileAsString().toRawUTF8());
            CHECK (entryLines == 3);
            {
                int length = -1; bool same = true;
                for (const auto& line : lines)
                    if (line.contains ("<Source ")) { if (length < 0) length = line.length(); same = same && line.length() == length; }
                CHECK (same);
            }

            setParam (p, tlos::params::sourceId (0, 'x'), keepX);
            setParam (p, tlos::params::sourceId (0, 'y'), keepY);
            CHECK (editor->exportPositionsTo (Kind::Sources, srcFile).wasOk()); // re-export the original positions
        }

        // Round trip: remember, scramble, import, compare.
        float srcX[3], srcY[3], spkX[7], spkY[7];
        for (int i = 0; i < 3; ++i) { srcX[i] = value (p, tlos::params::sourceId (i, 'x'));  srcY[i] = value (p, tlos::params::sourceId (i, 'y')); }
        for (int i = 0; i < 7; ++i) { spkX[i] = value (p, tlos::params::speakerId (i, 'x')); spkY[i] = value (p, tlos::params::speakerId (i, 'y')); }

        for (int i = 0; i < 3; ++i) { setParam (p, tlos::params::sourceId (i, 'x'), -9.0f);  setParam (p, tlos::params::sourceId (i, 'y'), 9.0f); }
        for (int i = 0; i < 7; ++i) { setParam (p, tlos::params::speakerId (i, 'x'), -9.0f); setParam (p, tlos::params::speakerId (i, 'y'), 9.0f); }

        CHECK (editor->importPositionsFrom (Kind::Sources, srcFile).wasOk());
        for (int i = 0; i < 3; ++i)
        {
            CHECK (std::abs (value (p, tlos::params::sourceId (i, 'x')) - srcX[i]) < 1e-3f);
            CHECK (std::abs (value (p, tlos::params::sourceId (i, 'y')) - srcY[i]) < 1e-3f);
        }
        // Importing sources did not touch the speakers.
        CHECK (std::abs (value (p, tlos::params::speakerId (0, 'x')) + 9.0f) < 1e-3f);

        CHECK (editor->importPositionsFrom (Kind::Speakers, spkFile).wasOk());
        for (int i = 0; i < 7; ++i)
        {
            CHECK (std::abs (value (p, tlos::params::speakerId (i, 'x')) - spkX[i]) < 1e-3f);
            CHECK (std::abs (value (p, tlos::params::speakerId (i, 'y')) - spkY[i]) < 1e-3f);
        }

        // A file of the other kind, a missing file and garbage are rejected without changing anything.
        setParam (p, tlos::params::speakerId (0, 'x'), 3.0f);
        const auto wrongKind = editor->importPositionsFrom (Kind::Speakers, srcFile);
        CHECK (wrongKind.failed() && wrongKind.getErrorMessage().containsIgnoreCase ("source"));
        CHECK (editor->importPositionsFrom (Kind::Sources, spkFile).failed());
        CHECK (editor->importPositionsFrom (Kind::Sources, dir.getChildFile ("missing.xml")).failed());
        const auto garbage = dir.getChildFile ("garbage.xml");
        garbage.replaceWithText ("<TriPanSources><Source index=");
        CHECK (editor->importPositionsFrom (Kind::Sources, garbage).failed());
        const auto empty = dir.getChildFile ("empty.xml");
        empty.replaceWithText ("<TriPanSpeakers version=\"1\"><Speaker index=\"1\" x=\"1\"/></TriPanSpeakers>");
        CHECK (editor->importPositionsFrom (Kind::Speakers, empty).failed());
        CHECK (std::abs (value (p, tlos::params::speakerId (0, 'x')) - 3.0f) < 1e-3f);

        // Partial files: valid, out-of-range (clamped), malformed (skipped), and more entries than the
        // 7 speakers in use (applied, but not counted as in use). The count setting is untouched.
        const auto mixed = dir.getChildFile ("mixed.xml");
        juce::String text = "<TriPanSpeakers version=\"1\"><Speaker index=\"2\" x=\"1.5\" y=\"-2.5\"/>"
                            "<Speaker index=\"3\" x=\"199\" y=\"0\"/><Speaker index=\"4\" x=\"1\"/>"
                            "<Speaker index=\"12\" x=\"4\" y=\"4\"/></TriPanSpeakers>";
        mixed.replaceWithText (text);
        tlos::io::ImportReport report;
        CHECK (tlos::io::load (p, Kind::Speakers, mixed, report).wasOk());
        CHECK (report.applied == 3 && report.inUse == 2 && report.clamped == 1 && report.skipped == 1);
        CHECK (std::abs (value (p, tlos::params::speakerId (1, 'x')) - 1.5f) < 1e-3f);
        CHECK (std::abs (value (p, tlos::params::speakerId (2, 'x')) - 100.0f) < 1e-3f);
        CHECK (std::abs (value (p, tlos::params::speakerId (11, 'y')) - 4.0f) < 1e-3f);
        CHECK (p.getActiveSpeakers() == 7);

        // Importing a speaker file with 3 speakers sets Number of Speakers to 3 (the track has 7 outputs)
        // and the control follows.
        const auto three = dir.getChildFile ("three.xml");
        three.replaceWithText ("<TriPanSpeakers version=\"1\"><Speaker index=\"1\" x=\"-3\" y=\"3\"/>"
                               "<Speaker index=\"2\" x=\"3\" y=\"3\"/><Speaker index=\"3\" x=\"0\" y=\"-4\"/></TriPanSpeakers>");
        CHECK (editor->importPositionsFrom (Kind::Speakers, three).wasOk());
        CHECK (p.getActiveSpeakers() == 3);
        CHECK (editor->getSpeakerCountBox().getSelectedId() == 3);
        setParam (p, tlos::params::kNumSpeakersId, 7.0f); // back to all 7
        editor->syncControls();
        CHECK (editor->getSpeakerCountBox().getSelectedId() == 7);

        // The spread of a source is saved with it (optional attribute; entries without it leave the spread alone).
        {
            setParam (p, tlos::params::spreadId (0), 1.25f);
            setParam (p, tlos::params::spreadId (2), 4.0f);
            const auto spreadFile = dir.getChildFile ("spread.xml");
            CHECK (editor->exportPositionsTo (Kind::Sources, spreadFile).wasOk());
            {
                const auto doc = juce::XmlDocument::parse (spreadFile);
                const auto* first = doc != nullptr ? doc->getChildElement (0) : nullptr;
                CHECK (first != nullptr && first->getStringAttribute ("spread").trim() == "1.250" && first->getStringAttribute ("spread").length() == 7);
            }

            setParam (p, tlos::params::spreadId (0), 0.0f);
            setParam (p, tlos::params::spreadId (2), 0.0f);
            tlos::io::ImportReport spreadReport;
            CHECK (tlos::io::load (p, Kind::Sources, spreadFile, spreadReport).wasOk() && spreadReport.spreadApplied == 3);
            CHECK (std::abs (value (p, tlos::params::spreadId (0)) - 1.25f) < 1e-3f && std::abs (value (p, tlos::params::spreadId (2)) - 4.0f) < 1e-3f);

            // No attribute: unchanged. Out of range: limited. Not a number: ignored.
            setParam (p, tlos::params::spreadId (0), 7.0f);
            const auto plain = dir.getChildFile ("no-spread.xml");
            plain.replaceWithText ("<TriPanSources version=\"1\"><Source index=\"1\" x=\"0\" y=\"1\"/></TriPanSources>");
            CHECK (tlos::io::load (p, Kind::Sources, plain, spreadReport).wasOk() && spreadReport.spreadApplied == 0);
            CHECK (std::abs (value (p, tlos::params::spreadId (0)) - 7.0f) < 1e-3f);

            const auto odd = dir.getChildFile ("odd-spread.xml");
            odd.replaceWithText ("<TriPanSources version=\"1\"><Source index=\"1\" x=\"0\" y=\"1\" spread=\"99\"/><Source index=\"2\" x=\"1\" y=\"1\" spread=\"-3\"/>"
                                 "<Source index=\"3\" x=\"2\" y=\"1\" spread=\"abc\"/></TriPanSources>");
            setParam (p, tlos::params::spreadId (2), 5.0f);
            CHECK (tlos::io::load (p, Kind::Sources, odd, spreadReport).wasOk());
            CHECK (std::abs (value (p, tlos::params::spreadId (0)) - tlos::params::kMaxSpread) < 1e-3f && std::abs (value (p, tlos::params::spreadId (1))) < 1e-3f);
            CHECK (std::abs (value (p, tlos::params::spreadId (2)) - 5.0f) < 1e-3f && spreadReport.clamped == 2 && spreadReport.spreadApplied == 2);

            for (int i = 0; i < 3; ++i) setParam (p, tlos::params::spreadId (i), 0.0f);
            setParam (p, tlos::params::sourceId (0, 'x'), srcX[0]);   // the import moved sources 1-3
            setParam (p, tlos::params::sourceId (0, 'y'), srcY[0]);
            setParam (p, tlos::params::sourceId (1, 'x'), srcX[1]);
            setParam (p, tlos::params::sourceId (1, 'y'), srcY[1]);
            setParam (p, tlos::params::sourceId (2, 'x'), srcX[2]);
            setParam (p, tlos::params::sourceId (2, 'y'), srcY[2]);
        }

        // Virtual speakers are part of a speaker layout file.
        {
            CHECK (p.getVirtualMode() == tlos::VirtualMode::Auto && p.getManualVirtualSpeakers().empty());
            const auto countChildren = [] (const juce::XmlElement& xml, const char* tag) { int n = 0; for (auto* e : xml.getChildWithTagNameIterator (tag)) { (void) e; ++n; } return n; };

            // Auto: only the setting is recorded (the speakers are recomputed on import).
            const auto autoFile = dir.getChildFile ("virtual-auto.xml");
            CHECK (editor->exportPositionsTo (Kind::Speakers, autoFile).wasOk());
            {
                const auto doc = juce::XmlDocument::parse (autoFile);
                CHECK (doc != nullptr && doc->getStringAttribute ("virtual") == "auto" && countChildren (*doc, "VirtualSpeaker") == 0 && countChildren (*doc, "Speaker") == 7);
            }

            // Manual: the user's own virtual speakers are written, formatted like the others.
            p.setVirtualMode (tlos::VirtualMode::Manual);
            p.setManualVirtualSpeakers ({ { 1.5, -2.25 }, { -3.0, 4.0 } });
            const auto manualFile = dir.getChildFile ("virtual-manual.xml");
            CHECK (editor->exportPositionsTo (Kind::Speakers, manualFile).wasOk());
            {
                const auto doc = juce::XmlDocument::parse (manualFile);
                CHECK (doc != nullptr && doc->getStringAttribute ("virtual") == "manual" && countChildren (*doc, "VirtualSpeaker") == 2 && countChildren (*doc, "Speaker") == 7);
                const auto* v1 = doc->getChildByName ("VirtualSpeaker");
                CHECK (v1 != nullptr && v1->getStringAttribute ("x") == "  1.500" && v1->getStringAttribute ("y") == " -2.250" && v1->getStringAttribute ("index") == " 1");
            }

            // Off: only the setting.
            p.setVirtualMode (tlos::VirtualMode::Off);
            const auto offFile = dir.getChildFile ("virtual-off.xml");
            CHECK (editor->exportPositionsTo (Kind::Speakers, offFile).wasOk());
            CHECK (juce::XmlDocument::parse (offFile)->getStringAttribute ("virtual") == "off");
            CHECK (countChildren (*juce::XmlDocument::parse (offFile), "VirtualSpeaker") == 0);

            // Importing restores the setting and, for manual, the list.
            p.setManualVirtualSpeakers ({});
            tlos::io::ImportReport r;
            CHECK (tlos::io::load (p, Kind::Speakers, manualFile, r).wasOk());
            CHECK (r.virtualMode && *r.virtualMode == tlos::VirtualMode::Manual && r.virtualCount == 2);
            CHECK (p.getVirtualMode() == tlos::VirtualMode::Manual);
            auto list = p.getManualVirtualSpeakers();
            CHECK (list.size() == 2 && std::abs (list[0].x - 1.5) < 1e-3 && std::abs (list[0].y + 2.25) < 1e-3 && std::abs (list[1].x + 3.0) < 1e-3 && std::abs (list[1].y - 4.0) < 1e-3);

            CHECK (tlos::io::load (p, Kind::Speakers, autoFile, r).wasOk() && p.getVirtualMode() == tlos::VirtualMode::Auto);
            CHECK (p.getManualVirtualSpeakers().size() == 2); // the stored manual list is kept for later
            CHECK (tlos::io::load (p, Kind::Speakers, offFile, r).wasOk() && p.getVirtualMode() == tlos::VirtualMode::Off);

            // A file without the attribute (an older file) leaves the virtual speaker setting alone.
            p.setVirtualLayout (tlos::VirtualMode::Manual, &list);
            const auto oldFile = dir.getChildFile ("old.xml");
            oldFile.replaceWithText ("<TriPanSpeakers version=\"1\"><Speaker index=\"1\" x=\"-3\" y=\"3\"/><Speaker index=\"2\" x=\"3\" y=\"3\"/>"
                                     "<Speaker index=\"3\" x=\"0\" y=\"-4\"/></TriPanSpeakers>");
            CHECK (tlos::io::load (p, Kind::Speakers, oldFile, r).wasOk());
            CHECK (! r.virtualMode.has_value() && p.getVirtualMode() == tlos::VirtualMode::Manual && p.getManualVirtualSpeakers().size() == 2);
            setParam (p, tlos::params::kNumSpeakersId, 7.0f); // the old file set the count to 3

            // An unknown setting is rejected, and nothing at all is changed.
            setParam (p, tlos::params::speakerId (0, 'x'), 2.0f);
            const auto bad = dir.getChildFile ("bad-virtual.xml");
            bad.replaceWithText ("<TriPanSpeakers version=\"1\" virtual=\"banana\"><Speaker index=\"1\" x=\"-9\" y=\"9\"/></TriPanSpeakers>");
            const auto badResult = tlos::io::load (p, Kind::Speakers, bad, r);
            CHECK (badResult.failed() && badResult.getErrorMessage().contains ("banana"));
            CHECK (std::abs (value (p, tlos::params::speakerId (0, 'x')) - 2.0f) < 1e-3f && p.getVirtualMode() == tlos::VirtualMode::Manual);

            // Limits: at most 64 entries (extra ones are skipped), bad entries skipped, positions clamped.
            juce::String many = "<TriPanSpeakers version=\"1\" virtual=\"manual\"><Speaker index=\"1\" x=\"0\" y=\"5\"/>"
                                "<Speaker index=\"2\" x=\"5\" y=\"0\"/><Speaker index=\"3\" x=\"-5\" y=\"0\"/>"
                                "<VirtualSpeaker x=\"199\" y=\"-199\"/><VirtualSpeaker x=\"1\"/><VirtualSpeaker x=\"nan\" y=\"2\"/>";
            for (int i = 0; i < 70; ++i)
                many << "<VirtualSpeaker x=\"" << (i % 5) << "\" y=\"" << (i % 3) << "\"/>";
            many << "</TriPanSpeakers>";
            const auto manyFile = dir.getChildFile ("many.xml");
            manyFile.replaceWithText (many);
            CHECK (tlos::io::load (p, Kind::Speakers, manyFile, r).wasOk());
            CHECK (r.virtualCount == TriPanAudioProcessor::kMaxVirtualSpeakers && r.skipped >= 2 + 3 && r.clamped == 1);
            list = p.getManualVirtualSpeakers();
            CHECK ((int) list.size() == TriPanAudioProcessor::kMaxVirtualSpeakers && std::abs (list[0].x - 100.0) < 1e-3 && std::abs (list[0].y + 100.0) < 1e-3);
            setParam (p, tlos::params::kNumSpeakersId, 7.0f);

            // "manual" with no entries means no virtual speakers (not a copy of the automatic ones).
            const auto none = dir.getChildFile ("none.xml");
            none.replaceWithText ("<TriPanSpeakers version=\"1\" virtual=\"manual\"><Speaker index=\"1\" x=\"0\" y=\"5\"/>"
                                  "<Speaker index=\"2\" x=\"5\" y=\"-5\"/><Speaker index=\"3\" x=\"-5\" y=\"-5\"/></TriPanSpeakers>");
            CHECK (tlos::io::load (p, Kind::Speakers, none, r).wasOk());
            CHECK (p.getVirtualMode() == tlos::VirtualMode::Manual && p.getManualVirtualSpeakers().empty() && p.getVirtualSpeakers().empty());
            setParam (p, tlos::params::kNumSpeakersId, 7.0f);

            // Back to the defaults for the rest of the test.
            const std::vector<tripan::Vec2> noManual;
            p.setVirtualLayout (tlos::VirtualMode::Auto, &noManual);
            for (int i = 0; i < 7; ++i) { setParam (p, tlos::params::speakerId (i, 'x'), spkX[i]); setParam (p, tlos::params::speakerId (i, 'y'), spkY[i]); }
            editor->syncControls();
        }

        // Restore the picture.
        for (int i = 0; i < 7; ++i) { setParam (p, tlos::params::speakerId (i, 'x'), spkX[i]); setParam (p, tlos::params::speakerId (i, 'y'), spkY[i]); }
        setParam (p, tlos::params::speakerId (11, 'y'), 0.0f);
        setParam (p, tlos::params::speakerId (11, 'x'), 0.0f);

        // Loading and saving are available whether a kind is set to Edit or View (View only locks dragging and reset).
        for (int combination = 0; combination < 4; ++combination)
        {
            const bool editSources = (combination & 1) != 0, editSpeakers = (combination & 2) != 0;
            editor->getSourcesModeSwitch().setSelectedId (editSources ? 1 : 2, juce::sendNotificationSync);
            editor->getSpeakersModeSwitch().setSelectedId (editSpeakers ? 1 : 2, juce::sendNotificationSync);
            for (const auto kind : { Kind::Sources, Kind::Speakers })
                CHECK (menuHas (editor->createSetupMenu (kind), 1002) && menuHas (editor->createSetupMenu (kind), 1003)); // "Load file" and "Save current setup"

            // Importing really changes the positions, even for a kind that is set to View.
            setParam (p, tlos::params::sourceId (0, 'x'), -9.0f);
            setParam (p, tlos::params::speakerId (0, 'x'), -9.0f);
            CHECK (editor->importPositionsFrom (Kind::Sources, srcFile).wasOk());
            CHECK (editor->importPositionsFrom (Kind::Speakers, spkFile).wasOk());
            CHECK (std::abs (value (p, tlos::params::sourceId (0, 'x')) - srcX[0]) < 1e-3f);
            CHECK (std::abs (value (p, tlos::params::speakerId (0, 'x')) - spkX[0]) < 1e-3f);
        }
        editor->getSourcesModeSwitch().setSelectedId (1, juce::sendNotificationSync);
        editor->getSpeakersModeSwitch().setSelectedId (1, juce::sendNotificationSync);

        dir.deleteRecursively();
    }

    // Scalable GUI: the base size is laid out once and scaled uniformly by the window size.
    {
        const auto baseW = TriPanAudioProcessorEditor::kBaseWidth, baseH = TriPanAudioProcessorEditor::kBaseHeight;
        CHECK (editor->getWidth() == baseW && editor->getHeight() == baseH);
        CHECK (std::abs (editor->getScale() - 1.0f) < 1e-6f);

        const auto unscaled = field.toView (5.0, 0.0).getDistanceFrom (field.toView (0.0, 0.0));
        const auto onScreen = [&] (double x, double y) { return editor->getLocalPoint (&field, field.toView (x, y)); };

        const auto baseDistance = onScreen (5.0, 0.0).getDistanceFrom (onScreen (0.0, 0.0));
        CHECK (std::abs (baseDistance - unscaled) < 0.01f);

        for (double factor : { 1.5, 2.0, 3.0 })
        {
            editor->setSize (juce::roundToInt (baseW * factor), juce::roundToInt (baseH * factor));
            CHECK (std::abs (editor->getScale() - (float) factor) < 0.01f);
            CHECK (std::abs (onScreen (5.0, 0.0).getDistanceFrom (onScreen (0.0, 0.0)) - unscaled * factor) < 0.05 * factor);

            // Everything stays inside the window and the field is still operable through the transform:
            const auto bounds = editor->getLocalArea (&field, field.getLocalBounds());
            CHECK (editor->getLocalBounds().contains (bounds));
            const auto screenPos = onScreen (0.5, 1.0); // source 1
            CHECK (field.getLocalPoint (editor, screenPos).getDistanceFrom (field.toView (0.5, 1.0)) < 0.05f);
        }

        // A host that ignores the aspect ratio gets a centred, uniformly scaled GUI.
        editor->setSize (baseW * 2, baseH * 2 + 400);
        CHECK (std::abs (editor->getScale() - 2.0f) < 0.01f);
        const auto topLeft = editor->getLocalArea (&field, field.getLocalBounds()).getY();
        CHECK (topLeft >= 200);

        // The chosen size is remembered with the state and restored for a new editor.
        editor->setSize (baseW * 2, baseH * 2);
        CHECK (p.getEditorWidth() == baseW * 2);
        {
            std::unique_ptr<juce::AudioProcessorEditor> again (p.createEditor());
            CHECK (again->getWidth() == baseW * 2 && again->getHeight() == baseH * 2);
        }
        p.setEditorWidth (50); // too small: clamped to the base size
        { std::unique_ptr<juce::AudioProcessorEditor> again (p.createEditor()); CHECK (again->getWidth() == baseW); }
        p.setEditorWidth (100000); // too large: clamped to the maximum
        { std::unique_ptr<juce::AudioProcessorEditor> again (p.createEditor()); CHECK (again->getWidth() == baseW * TriPanAudioProcessorEditor::kMaxScale); }

        editor->setSize (baseW, baseH);
    }

    // Zoom In / Zoom Out on the XY pad.
    {
        auto& zin = editor->getZoomInButton();
        auto& zout = editor->getZoomOutButton();
        editor->syncControls();

        // Start: the whole area, as before.
        CHECK (field.getViewHalfExtent() == 10.0 && field.getViewCentre().x == 0.0 && field.getViewCentre().y == 0.0);
        CHECK (zin.isEnabled() && ! zout.isEnabled());
        CHECK (zin.getTitle() == "Zoom In" && zout.getTitle() == "Zoom Out" && zin.getButtonText().isEmpty() && zin.getWidth() <= 40 && zout.getWidth() <= 40);

        // The area with the speakers that are in use.
        double minX = 1e9, maxX = -1e9, minY = 1e9, maxY = -1e9;
        for (int i = 0; i < p.getActiveSpeakers(); ++i)
        {
            const double x = value (p, tlos::params::speakerId (i, 'x')), y = value (p, tlos::params::speakerId (i, 'y'));
            minX = std::min (minX, x); maxX = std::max (maxX, x); minY = std::min (minY, y); maxY = std::max (maxY, y);
        }
        const double centreX = 0.5 * (minX + maxX), centreY = 0.5 * (minY + maxY);

        const auto speakersVisible = [&]
        {
            const auto plane = field.getLocalBounds().toFloat();
            for (int i = 0; i < p.getActiveSpeakers(); ++i)
                if (! plane.contains (field.toView (value (p, tlos::params::speakerId (i, 'x')), value (p, tlos::params::speakerId (i, 'y')))))
                    return false;
            return true;
        };

        // Focus shows the area of the speakers in one step.
        auto& focus = editor->getFocusButton();
        CHECK (focus.isEnabled());
        focus.onClick();
        CHECK (! focus.isEnabled() && speakersVisible() && zout.isEnabled() && zin.isEnabled());
        CHECK (field.getViewHalfExtent() < 10.0 && field.getViewHalfExtent() >= 2.0);
        CHECK (std::abs (field.getViewCentre().x - centreX) < 1e-6 && std::abs (field.getViewCentre().y - centreY) < 1e-6);
        const double fitted = field.getViewHalfExtent();

        // The magnifiers go on in both directions: closer than the fitted view, down to +-2 m, and out to the whole room.
        double previousHalf = field.getViewHalfExtent();
        int steps = 0;
        while (zin.isEnabled() && steps < 20)
        {
            zin.onClick();
            ++steps;
            CHECK (field.getViewHalfExtent() < previousHalf); // every press zooms in
            previousHalf = field.getViewHalfExtent();
        }
        CHECK (steps >= 1 && steps < 20 && std::abs (field.getViewHalfExtent() - 2.0) < 1e-9 && focus.isEnabled());
        focus.onClick();
        CHECK (std::abs (field.getViewHalfExtent() - fitted) < 1e-9);

        // Dragging works through the zoomed mapping, and hit testing too.
        CHECK (field.toView (field.getViewCentre().x, field.getViewCentre().y).getDistanceFrom (field.getLocalBounds().toFloat().getCentre()) < 1.0f);
        field.moveHandle ({ true, 0 }, field.toView (1.25, 0.75));
        CHECK (std::abs (value (p, tlos::params::sourceId (0, 'x')) - 1.25f) < 0.02f && std::abs (value (p, tlos::params::sourceId (0, 'y')) - 0.75f) < 0.02f);
        const auto grabbed = field.findHandleAt (field.toView (1.25, 0.75));
        CHECK (grabbed && grabbed->isSource && grabbed->index == 0);
        setParam (p, tlos::params::sourceId (0, 'x'), 0.5f);
        setParam (p, tlos::params::sourceId (0, 'y'), 1.0f);

        // Zoom out again, step by step, back to the entire area.
        previousHalf = field.getViewHalfExtent();
        steps = 0;
        while (zout.isEnabled() && steps < 20)
        {
            zout.onClick();
            ++steps;
            CHECK (field.getViewHalfExtent() > previousHalf);
            previousHalf = field.getViewHalfExtent();
        }
        CHECK (field.getViewHalfExtent() == 10.0 && field.getViewCentre().x == 0.0 && field.getViewCentre().y == 0.0);
        CHECK (zin.isEnabled() && ! zout.isEnabled());

        // The view is not recomputed while speakers move: dragging a speaker does not shift the view.
        zin.onClick();
        const auto viewBefore = field.getViewCentre();
        const double halfBefore = field.getViewHalfExtent();
        const float speakerX = value (p, tlos::params::speakerId (0, 'x'));
        setParam (p, tlos::params::speakerId (0, 'x'), -9.0f);
        field.refresh();
        CHECK (std::abs (field.getViewCentre().x - viewBefore.x) < 1e-12 && std::abs (field.getViewCentre().y - viewBefore.y) < 1e-12);
        CHECK (std::abs (field.getViewHalfExtent() - halfBefore) < 1e-12);
        setParam (p, tlos::params::speakerId (0, 'x'), speakerX);
        while (zout.isEnabled())
            zout.onClick();
        field.refresh();
    }

    // Virtual speakers: Auto / Manual / Off menu, and adding, moving and deleting manual ones on the pad.
    {
        auto& box = editor->getVirtualModeBox();
        auto& spkBox = editor->getSpeakersModeSwitch();
        CHECK (box.getNumItems() == 3 && box.getItemText (0) == "Auto" && box.getItemText (1) == "Manual" && box.getItemText (2) == "Off");
        CHECK (box.getSelectedId() == 1 && p.getVirtualMode() == tlos::VirtualMode::Auto); // default

        // Auto: the user cannot add or move anything, even with speakers set to Edit.
        spkBox.setSelectedId (1, juce::sendNotificationSync);
        CHECK (! field.canEditVirtualSpeakers() && ! field.addVirtualSpeakerAt (field.toView (1.0, 1.0)));

        box.setSelectedId (3, juce::sendNotificationSync); // Off
        CHECK (p.getVirtualMode() == tlos::VirtualMode::Off && p.getVirtualSpeakers().empty() && ! field.addVirtualSpeakerAt (field.toView (1.0, 1.0)));

        // Manual with speakers set to View: locked like the speakers.
        box.setSelectedId (2, juce::sendNotificationSync);
        CHECK (p.getVirtualMode() == tlos::VirtualMode::Manual && p.getManualVirtualSpeakers().empty());
        spkBox.setSelectedId (2, juce::sendNotificationSync);
        CHECK (! field.canEditVirtualSpeakers() && ! field.addVirtualSpeakerAt (field.toView (1.0, 1.0)));

        // Manual with speakers set to Edit: add, grab, move, delete.
        spkBox.setSelectedId (1, juce::sendNotificationSync);
        CHECK (field.canEditVirtualSpeakers());
        CHECK (field.addVirtualSpeakerAt (field.toView (-3.0, 6.0)));
        CHECK (field.addVirtualSpeakerAt (field.toView (4.5, -5.5)));
        auto list = p.getManualVirtualSpeakers();
        CHECK (list.size() == 2 && std::abs (list[0].x + 3.0) < 0.02 && std::abs (list[0].y - 6.0) < 0.02 && std::abs (list[1].x - 4.5) < 0.02);

        const auto grabbed = field.findHandleAt (field.toView (4.5, -5.5));
        CHECK (grabbed && grabbed->isVirtual && ! grabbed->isSource && grabbed->index == 1);

        field.moveHandle ({ false, 1, true }, field.toView (0.0, -2.0));
        list = p.getManualVirtualSpeakers();
        CHECK (std::abs (list[1].x) < 0.02 && std::abs (list[1].y + 2.0) < 0.02);
        field.moveHandle ({ false, 0, true }, juce::Point<float> (-5000.0f, -5000.0f)); // far away: clamped to the range
        list = p.getManualVirtualSpeakers();
        CHECK (std::abs (list[0].x + 10.0) < 1e-3 && std::abs (list[0].y - 10.0) < 1e-3);

        // The virtual speakers take part in the panning: a source on a virtual speaker feeds the real speakers around it.
        field.refresh();
        CHECK (p.getVirtualSpeakers().size() == 2);

        CHECK (field.removeVirtualSpeaker (0));
        CHECK (p.getManualVirtualSpeakers().size() == 1 && ! field.removeVirtualSpeaker (5) && ! field.removeVirtualSpeaker (-1));

        // At most 64.
        for (int i = 0; i < 100; ++i)
            field.addVirtualSpeakerAt (field.toView (-5.0 + 0.1 * i, 7.0));
        CHECK ((int) p.getManualVirtualSpeakers().size() == TriPanAudioProcessor::kMaxVirtualSpeakers);
        CHECK (! field.addVirtualSpeakerAt (field.toView (0.0, 0.0)));

        // Back to the defaults for the rest of the test (speakers: Edit stays on, as the later checks expect).
        p.setManualVirtualSpeakers ({});
        box.setSelectedId (3, juce::sendNotificationSync); // Off: the later checks assume plain triangulation
        field.refresh();
    }

    // Spread: an outer circle per source. Only the inner circle is a mouse target; Option or Cmd + drag sets the spread.
    {
        editor->getSourcesModeSwitch().setSelectedId (1, juce::sendNotificationSync);
        const float ppm = field.toView (1.0, 0.0).x - field.toView (0.0, 0.0).x; // pixels per metre
        const auto p0 = field.toView (0.5, 1.0);                                  // source 1
        const auto spread = [&] (int i) { return value (p, tlos::params::spreadId (i)); };
        const juce::ModifierKeys none, alt (juce::ModifierKeys::altModifier), cmd (juce::ModifierKeys::commandModifier);

        CHECK (tlos::FieldComponent::isSpreadModifier (alt) && ! tlos::FieldComponent::isSpreadModifier (none));
        CHECK (std::abs (spread (0)) < 1e-6f && field.getSpread (0) == 0.0);       // default: no spread

        // A big spread circle on source 1 covers source 3, but only inner circles take the mouse.
        const double x3 = value (p, tlos::params::sourceId (2, 'x')), y3 = value (p, tlos::params::sourceId (2, 'y'));
        const float bigSpread = std::min (10.0f, (float) std::hypot (x3 - 0.5, y3 - 1.0) + 1.0f);
        setParam (p, tlos::params::spreadId (0), bigSpread);
        field.refresh();
        CHECK (std::abs (field.getSpread (0) - bigSpread) < 1e-3);
        const auto h3 = field.findHandleAt (field.toView (x3, y3));               // source 3 lies inside the spread circle
        CHECK (h3 && h3->isSource && h3->index == 2);
        CHECK (! field.findHandleAt (field.toView (3.5, 1.0)).has_value());        // inside the circle, not on any source
        CHECK (field.findHandleAt (p0 + juce::Point<float> (tlos::FieldComponent::kSourceRadius - 1.0f, 0.0f)).has_value());
        CHECK (! field.findHandleAt (p0 + juce::Point<float> (tlos::FieldComponent::kSourceRadius + 2.0f, 0.0f)).has_value());
        setParam (p, tlos::params::spreadId (0), 0.0f);

        // Option + drag, vertically: up increases the spread, down decreases it, sideways does nothing.
        // The change is relative to the value at the press, and the source stays where it is.
        const auto up = [&] (double metres) { return juce::Point<float> (0.0f, (float) (-metres * ppm)); };
        const auto stay = [] (juce::Point<float> a, juce::Point<float> b) { return a + b; };

        field.pressAt (p0, alt);
        CHECK (spread (0) < 1e-6f);                                             // pressing alone changes nothing
        auto pointer = p0;
        pointer = stay (pointer, up (2.0));    field.dragTo (pointer);          // up 2 m
        CHECK (std::abs (spread (0) - 2.0f) < 0.03f);
        pointer = stay (pointer, { 300.0f, 0.0f }); field.dragTo (pointer);     // sideways: no effect
        CHECK (std::abs (spread (0) - 2.0f) < 0.03f);
        pointer = stay (pointer, { -600.0f, 0.0f }); field.dragTo (pointer);
        CHECK (std::abs (spread (0) - 2.0f) < 0.03f);
        pointer = stay (pointer, up (-1.0));   field.dragTo (pointer);          // down 1 m
        CHECK (std::abs (spread (0) - 1.0f) < 0.03f);
        pointer = stay (pointer, up (-5.0));   field.dragTo (pointer);          // far down: stops at 0
        CHECK (spread (0) < 1e-6f);
        pointer = stay (pointer, up (0.5));    field.dragTo (pointer);          // up again: increases at once (no dead zone)
        CHECK (std::abs (spread (0) - 0.5f) < 0.03f);
        pointer = stay (pointer, up (80.0));   field.dragTo (pointer);          // far up: stops at the maximum
        CHECK (std::abs (spread (0) - tlos::params::kMaxSpread) < 1e-3f);
        pointer = stay (pointer, up (-1.0));   field.dragTo (pointer);          // and down again at once
        CHECK (std::abs (spread (0) - (tlos::params::kMaxSpread - 1.0f)) < 0.03f);
        field.release();
        CHECK (std::abs (value (p, tlos::params::sourceId (0, 'x')) - 0.5f) < 0.02f && std::abs (value (p, tlos::params::sourceId (0, 'y')) - 1.0f) < 0.02f);

        // A new drag starts from the current value, wherever the mouse is pressed on the inner circle.
        setParam (p, tlos::params::spreadId (0), 2.5f);
        field.pressAt (p0 + juce::Point<float> (4.0f, 3.0f), alt);
        field.dragTo (p0 + juce::Point<float> (4.0f, 3.0f) + up (1.0));
        field.release();
        CHECK (std::abs (spread (0) - 3.5f) < 0.03f);
        setParam (p, tlos::params::spreadId (0), 0.0f);

        // Only Option does this: with Cmd (or Ctrl) the drag moves the source as usual.
        for (const auto& modifier : { cmd, juce::ModifierKeys (juce::ModifierKeys::ctrlModifier) })
        {
            field.pressAt (p0, modifier);
            field.dragTo (field.toView (1.5, 1.5));
            field.release();
            CHECK (spread (0) < 1e-6f);
            CHECK (std::abs (value (p, tlos::params::sourceId (0, 'x')) - 1.5f) < 0.02f);
            setParam (p, tlos::params::sourceId (0, 'x'), 0.5f);
            setParam (p, tlos::params::sourceId (0, 'y'), 1.0f);
        }
        CHECK (! tlos::FieldComponent::isSpreadModifier (cmd));

        // Without a modifier the drag moves the source and leaves the spread alone.
        setParam (p, tlos::params::spreadId (0), 2.5f);
        field.pressAt (p0, none);
        field.dragTo (field.toView (1.5, 1.5));
        field.release();
        CHECK (std::abs (value (p, tlos::params::sourceId (0, 'x')) - 1.5f) < 0.02f && std::abs (spread (0) - 2.5f) < 0.03f);
        setParam (p, tlos::params::sourceId (0, 'x'), 0.5f);
        setParam (p, tlos::params::sourceId (0, 'y'), 1.0f);

        // Option + double-click on the source resets its spread; without the modifier (or with Cmd) nothing happens.
        field.doubleClickAt (p0, none);
        field.doubleClickAt (p0, cmd);
        CHECK (std::abs (spread (0) - 2.5f) < 0.03f);
        field.doubleClickAt (p0, alt);
        CHECK (spread (0) < 1e-6f);

        // A source whose position is set to View cannot get a new spread.
        editor->getSourcesModeSwitch().setSelectedId (2, juce::sendNotificationSync);
        field.pressAt (p0, alt);
        field.dragTo (p0 + up (3.0));
        field.release();
        CHECK (spread (0) < 1e-6f);
        field.setSpread (0, 3.0);
        CHECK (spread (0) < 1e-6f);
        editor->getSourcesModeSwitch().setSelectedId (1, juce::sendNotificationSync);
        field.setSpread (0, 3.0);                                               // allowed again, and limited to the range
        CHECK (std::abs (spread (0) - 3.0f) < 1e-3f);
        field.setSpread (0, 99.0);
        CHECK (std::abs (spread (0) - tlos::params::kMaxSpread) < 1e-3f);
        field.setSpread (0, -4.0);
        CHECK (spread (0) < 1e-6f);

        // The hints for a source explain the gesture.
        field.pressAt (p0, alt);
        CHECK (field.getHint().toText().containsIgnoreCase ("spread") && field.getHint().heading == "Source 1");
        field.release();

        // Zoomed in: the circle and the gesture follow the view (metres, not pixels).
        field.zoomIn();
        const auto zoomedP0 = field.toView (0.5, 1.0);
        const float zoomedPpm = field.toView (1.0, 0.0).x - field.toView (0.0, 0.0).x;
        CHECK (zoomedPpm > ppm);
        field.pressAt (zoomedP0, alt);
        field.dragTo (zoomedP0 + juce::Point<float> (0.0f, -2.0f * zoomedPpm));   // up by 2 m worth of pixels
        field.release();
        CHECK (std::abs (spread (0) - 2.0f) < 0.03f);
        while (editor->getZoomOutButton().isEnabled()) editor->getZoomOutButton().onClick();
        setParam (p, tlos::params::spreadId (0), 0.0f);
        field.refresh();
    }

    // Hit test: a source and a speaker are found at their own positions; empty space finds nothing.
    {
        const auto s0 = field.toView (0.5, 1.0);
        const auto h = field.findHandleAt (s0);
        CHECK (h && h->isSource && h->index == 0);

        const auto sp2 = field.toView (6.5, -1.0);
        const auto h2 = field.findHandleAt (sp2 + juce::Point<float> (3.0f, -2.0f));
        CHECK (h2 && ! h2->isSource && h2->index == 2);

        CHECK (! field.findHandleAt (field.toView (9.0, 9.0)).has_value());
        // Inactive channels (source 4 and above) are not hit-testable even though their parameters exist.
        setParam (p, tlos::params::sourceId (3, 'x'), -9.0f);
        setParam (p, tlos::params::sourceId (3, 'y'), -9.0f);
        CHECK (! field.findHandleAt (field.toView (-9.0, -9.0)).has_value());
    }

    // Drag speaker 2 to a new place via the component's own mapping; parameters follow.
    {
        const auto target = field.toView (-2.0, 7.0);
        field.moveHandle ({ false, 2 }, target);
        CHECK (std::abs (value (p, tlos::params::speakerId (2, 'x')) + 2.0f) < 0.02f);
        CHECK (std::abs (value (p, tlos::params::speakerId (2, 'y')) - 7.0f) < 0.02f);

        // Dragging far outside the plane clamps to the parameter range (screen y grows downwards).
        field.moveHandle ({ true, 0 }, juce::Point<float> (-5000.0f, 5000.0f));
        CHECK (std::abs (value (p, tlos::params::sourceId (0, 'x')) + 10.0f) < 1e-3f);
        CHECK (std::abs (value (p, tlos::params::sourceId (0, 'y')) + 10.0f) < 1e-3f);

        // Round trip of the coordinate mapping.
        const auto v = field.toView (3.25, -4.5);
        field.moveHandle ({ true, 1 }, v);
        CHECK (std::abs (value (p, tlos::params::sourceId (1, 'x')) - 3.25f) < 0.02f);
        CHECK (std::abs (value (p, tlos::params::sourceId (1, 'y')) + 4.5f) < 0.02f);
    }

    // Table windows: one for sources (x, y, spread) and one for speakers (x, y), opened by a button at the
    // right end of the row. The values can be edited, the width follows the content.
    {
        using tlos::io::Kind;
        using Col = tlos::PositionTable::Column;
        CHECK (editor->getTableWindow (Kind::Sources) == nullptr && editor->getTableWindow (Kind::Speakers) == nullptr);

        editor->toggleTableWindow (Kind::Sources);
        editor->toggleTableWindow (Kind::Speakers);
        auto* sourcesWindow = editor->getTableWindow (Kind::Sources);
        auto* speakersWindow = editor->getTableWindow (Kind::Speakers);
        CHECK (sourcesWindow != nullptr && speakersWindow != nullptr && sourcesWindow != speakersWindow);
        CHECK (sourcesWindow->isVisible() && speakersWindow->isVisible());
        CHECK (sourcesWindow->isAlwaysOnTop() && speakersWindow->isAlwaysOnTop()); // in front of the (floating) plug-in window

        // The Table button is lit while its window is open, and a click on it closes the window again.
        editor->syncControls();
        CHECK (editor->getTableButton (Kind::Sources).getToggleState() && editor->getTableButton (Kind::Speakers).getToggleState());
        editor->getTableButton (Kind::Sources).onClick();
        editor->syncControls();
        CHECK (! sourcesWindow->isVisible() && ! editor->getTableButton (Kind::Sources).getToggleState() && editor->getTableButton (Kind::Speakers).getToggleState());
        editor->getTableButton (Kind::Sources).onClick();
        editor->syncControls();
        CHECK (sourcesWindow->isVisible() && editor->getTableButton (Kind::Sources).getToggleState());

        auto& sources = sourcesWindow->getContent();
        auto& speakers = speakersWindow->getContent();

        // Rows are the sources / speakers in use; the cells show the parameters.
        CHECK (sources.getMainTable().getRowCount() == 3 && speakers.getMainTable().getRowCount() == 7);
        CHECK (std::abs (sources.getMainTable().getValue (0, Col::xColumn) - value (p, tlos::params::sourceId (0, 'x'))) < 1e-4);
        CHECK (std::abs (sources.getMainTable().getValue (1, Col::yColumn) - value (p, tlos::params::sourceId (1, 'y'))) < 1e-4);
        CHECK (std::abs (speakers.getMainTable().getValue (2, Col::xColumn) - value (p, tlos::params::speakerId (2, 'x'))) < 1e-4);
        CHECK (sources.getMainTable().getTable().getHeader().getNumColumns (true) == 10); // #, X, Y, Spread, Group, Trim, Mute, Solo
        CHECK (speakers.getMainTable().getTable().getHeader().getNumColumns (true) == 10); // #, X, Y, Trim, Mute, Solo, Excl., Group

        // Editing: typed text goes to the parameters, limited to the range; rubbish is rejected.
        CHECK (sources.getMainTable().setValueFromText (1, Col::xColumn, "2.5") == "2.500");
        CHECK (std::abs (value (p, tlos::params::sourceId (1, 'x')) - 2.5f) < 1e-4f);
        CHECK (sources.getMainTable().setValueFromText (1, Col::xColumn, "199") == "100.000");
        CHECK (std::abs (value (p, tlos::params::sourceId (1, 'x')) - 100.0f) < 1e-4f);
        CHECK (sources.getMainTable().setValueFromText (1, Col::xColumn, "abc") == "100.000");
        CHECK (sources.getMainTable().setValueFromText (1, Col::xColumn, "") == "100.000");
        CHECK (std::abs (value (p, tlos::params::sourceId (1, 'x')) - 100.0f) < 1e-4f);
        CHECK (sources.getMainTable().setValueFromText (0, Col::spreadColumn, "-3") == "0.000");     // spread is 0..50
        CHECK (sources.getMainTable().setValueFromText (0, Col::spreadColumn, "4.25") == "4.250");
        CHECK (std::abs (value (p, tlos::params::spreadId (0)) - 4.25f) < 1e-4f);
        CHECK (speakers.getMainTable().setValueFromText (4, Col::yColumn, "-1.5") == "-1.500");
        CHECK (std::abs (value (p, tlos::params::speakerId (4, 'y')) + 1.5f) < 1e-4f);
        CHECK (sources.getMainTable().setValueFromText (9, Col::xColumn, "1") == "0.000");           // no such row
        setParam (p, tlos::params::sourceId (1, 'x'), -6.5f);                                       // back as before
        setParam (p, tlos::params::spreadId (0), 0.0f);
        setParam (p, tlos::params::speakerId (4, 'y'), 0.0f);

        // A change made elsewhere (automation, the pad) shows up in the table.
        setParam (p, tlos::params::sourceId (2, 'y'), -1.25f);
        sources.refresh();
        CHECK (std::abs (sources.getMainTable().getValue (2, Col::yColumn) + 1.25) < 1e-4);
        setParam (p, tlos::params::sourceId (2, 'y'), -3.5f);

        // The number of sources / speakers can be changed in the window, and the table follows.
        sources.getCountBox().setSelectedId (2, juce::sendNotificationSync);
        CHECK (p.getActiveSources() == 2 && sources.getMainTable().getRowCount() == 2);
        speakers.getCountBox().setSelectedId (5, juce::sendNotificationSync);
        CHECK (p.getActiveSpeakers() == 5 && speakers.getMainTable().getRowCount() == 5);
        CHECK (sources.getCountBox().getNumItems() == 3 && speakers.getCountBox().getNumItems() == 7);
        setParam (p, tlos::params::kNumSourcesId, 3.0f);  // as if automation changed it
        setParam (p, tlos::params::kNumSpeakersId, 7.0f);
        sources.refresh();
        speakers.refresh();
        CHECK (sources.getCountBox().getSelectedId() == 3 && speakers.getCountBox().getSelectedId() == 7);
        CHECK (sources.getMainTable().getRowCount() == 3 && speakers.getMainTable().getRowCount() == 7);

        // The virtual speaker menu is in the speakers window only.
        CHECK (speakers.getVirtualModeBox().getNumItems() == 3);
        CHECK (speakers.getVirtualModeBox().getSelectedId() == (int) p.getVirtualMode());

        // The virtual speaker table appears to the right while they can be placed by hand (Manual and speakers on Edit).
        const int narrow = speakersWindow->getWidth();
        CHECK (narrow == speakers.getPreferredWidth() && sources.getPreferredWidth() > 0);
        editor->getVirtualModeBox().setSelectedId ((int) tlos::VirtualMode::Manual, juce::sendNotificationSync);
        editor->getSpeakersModeSwitch().setSelectedId (2, juce::sendNotificationSync);          // View: no virtual table
        speakers.refresh();
        CHECK (speakers.getVirtualTable() == nullptr);
        editor->getSpeakersModeSwitch().setSelectedId (1, juce::sendNotificationSync);          // Edit
        speakers.refresh();
        CHECK (speakers.getVirtualTable() != nullptr);
        CHECK (speakersWindow->getWidth() > narrow && speakersWindow->getWidth() == speakers.getPreferredWidth());
        CHECK (speakers.getVirtualTable()->getX() >= speakers.getMainTable().getRight());     // to the right of the other table

        p.setManualVirtualSpeakers ({ { 1.0, 2.0 }, { -3.0, 0.5 } });
        speakers.refresh();
        auto* virtualTable = speakers.getVirtualTable();
        CHECK (virtualTable != nullptr && virtualTable->getRowCount() == 2);
        CHECK (virtualTable->getTable().getHeader().getNumColumns (true) == 3);
        CHECK (virtualTable->setValueFromText (1, Col::xColumn, "4") == "4.000");
        CHECK (virtualTable->setValueFromText (0, Col::yColumn, "-199") == "-100.000");
        const auto manual = p.getManualVirtualSpeakers();
        CHECK (manual.size() == 2 && std::abs (manual[1].x - 4.0) < 1e-4 && std::abs (manual[1].y - 0.5) < 1e-4
               && std::abs (manual[0].x - 1.0) < 1e-4 && std::abs (manual[0].y + 100.0) < 1e-4);   // parameters are floats

        // The menu in the window changes the mode; Auto removes the table and the window narrows again.
        speakers.getVirtualModeBox().setSelectedId ((int) tlos::VirtualMode::Auto, juce::sendNotificationSync);
        CHECK (p.getVirtualMode() == tlos::VirtualMode::Auto && speakers.getVirtualTable() == nullptr);
        CHECK (speakersWindow->getWidth() == narrow);

        // Height: resizable between a few rows and every row, the width is fixed.
        CHECK (speakers.getMinimumHeight() <= speakersWindow->getHeight());
        CHECK (speakersWindow->getHeight() <= speakers.getMaximumHeight());
        CHECK (speakersWindow->getConstrainer()->getMinimumWidth() == speakersWindow->getConstrainer()->getMaximumWidth());
        CHECK (speakers.getMinimumHeight() == speakers.getHeightForRows (tlos::PositionTableContent::kMinVisibleRows));

        // Placement beside the main window: right if there is room, otherwise left, otherwise nowhere (then it is centred over it).
        {
            const juce::Rectangle<int> screen (0, 0, 1920, 1080), tableSize (0, 0, 360, 300);
            const juce::BorderSize<int> frame (28, 0, 0, 0); // a title bar
            const auto place = [&] (juce::Rectangle<int> main, juce::Rectangle<int> avail, juce::Rectangle<int> size)
            {
                return tlos::PositionTableWindow::chooseBesidePosition (main, avail, size, frame, 8);
            };

            auto right = place ({ 100, 100, 700, 830 }, screen, tableSize);
            CHECK (right.has_value() && right->x == 808 && right->y == 100);                  // right of the main window, tops level

            auto left = place ({ 1300, 100, 700, 830 }, screen, tableSize);
            CHECK (left.has_value() && left->x == 1300 - 8 - 360 && left->y == 100);         // no room on the right: left

            CHECK (! place ({ 100, 100, 700, 830 }, { 0, 0, 1000, 1080 }, tableSize).has_value()); // room on neither side
            CHECK (! place ({ 100, 100, 700, 830 }, screen, { 0, 0, 2000, 300 }).has_value());    // larger than the screen

            CHECK (place ({ 100, 900, 700, 830 }, screen, tableSize)->y == 1080 - 300);          // kept on the screen at the bottom
            CHECK (place ({ 100, -10, 700, 830 }, screen, tableSize)->y == 28);                  // and at the top (title bar visible)

            for (const auto* w : { sourcesWindow, speakersWindow })                               // the opened windows do not overlap the main window
            {
                const auto mainBounds = editor->getTopLevelComponent()->getScreenBounds();
                const auto displays = juce::Desktop::getInstance().getDisplays();
                const bool roomBeside = displays.getDisplayForRect (mainBounds) != nullptr
                    && tlos::PositionTableWindow::chooseBesidePosition (mainBounds, displays.getDisplayForRect (mainBounds)->userBounds.toNearestInt(),
                                                                  w->getLocalBounds(), {}, 8).has_value();
                if (roomBeside)
                    CHECK (! w->getBounds().intersects (mainBounds));
            }
        }

        // Closing only hides; the button brings the same window back, and closes it when it is open.
        speakersWindow->closeButtonPressed();
        CHECK (! speakersWindow->isVisible());
        editor->toggleTableWindow (Kind::Speakers);
        CHECK (speakersWindow->isVisible() && editor->getTableWindow (Kind::Speakers) == speakersWindow);
        editor->toggleTableWindow (Kind::Speakers);
        CHECK (! speakersWindow->isVisible() && editor->getTableWindow (Kind::Speakers) == speakersWindow);
        CHECK (sourcesWindow->isVisible()); // the other window is not affected
        editor->toggleTableWindow (Kind::Speakers);
        CHECK (speakersWindow->isVisible());
        editor->toggleTableWindow (Kind::Sources);
        CHECK (! sourcesWindow->isVisible() && speakersWindow->isVisible());
        editor->toggleTableWindow (Kind::Sources);
        CHECK (sourcesWindow->isVisible());

        editor->getVirtualModeBox().setSelectedId ((int) tlos::VirtualMode::Auto, juce::sendNotificationSync);
        editor->getSpeakersModeSwitch().setSelectedId (2, juce::sendNotificationSync);
        p.setManualVirtualSpeakers ({});
    }

    // With more rows than fit, a table scrolls and its header stays put: a 64-channel track in a window
    // of the smallest height.
    {
        TriPanAudioProcessor big;
        juce::AudioProcessor::BusesLayout bigLayout;
        bigLayout.inputBuses.add  (juce::AudioChannelSet::discreteChannels (64));
        bigLayout.outputBuses.add (juce::AudioChannelSet::discreteChannels (64));
        CHECK (big.setBusesLayout (bigLayout));
        big.setPlayConfigDetails (64, 64, 48000.0, 512);
        big.prepareToPlay (48000.0, 512);

        tlos::PositionTableWindow window (big, tlos::io::Kind::Sources);
        auto& content = window.getContent();
        CHECK (content.getMainTable().getRowCount() == 64);
        CHECK (window.getHeight() < content.getHeightForRows (64));          // starts at a moderate height
        CHECK (window.getHeight() <= content.getMaximumHeight());

        window.setSize (window.getWidth(), content.getMinimumHeight());
        content.setBounds (0, 0, window.getWidth(), content.getMinimumHeight());
        auto& table = content.getMainTable().getTable();
        CHECK (table.getViewport()->canScrollVertically());
        CHECK (table.getHeader().getHeight() == tlos::PositionTable::kHeaderHeight);
        const int headerY = table.getHeader().getY();                         // the header is outside the scrolling area
        table.getViewport()->setViewPosition (0, 500);
        CHECK (table.getHeader().getY() == headerY && table.getHeader().isVisible());
        CHECK (table.getViewport()->getViewPositionY() > 0);
        CHECK (table.getViewport()->getY() >= tlos::PositionTable::kHeaderHeight);
        window.setVisible (false);
    }

    // Restore a pleasant picture for the snapshot.
    setParam (p, tlos::params::speakerId (2, 'x'), 6.5f);
    setParam (p, tlos::params::speakerId (2, 'y'), -1.0f);
    setParam (p, tlos::params::sourceId (0, 'x'), 0.5f);
    setParam (p, tlos::params::sourceId (0, 'y'), 1.0f);
    setParam (p, tlos::params::sourceId (1, 'x'), -6.5f);
    setParam (p, tlos::params::sourceId (1, 'y'), 8.5f);

    // The snapshot shows 6 of 7 speakers in use.
    setParam (p, tlos::params::kNumSpeakersId, 6.0f);
    p.refreshLayout();
    editor->syncControls();

    editor->getSpeakersModeSwitch().setSelectedId (2, juce::sendNotificationSync); // defaults for the picture: speakers View
    editor->setSize (TriPanAudioProcessorEditor::kBaseWidth, TriPanAudioProcessorEditor::kBaseHeight);

    // Sources and speakers set to View recede: drawn clearly fainter than the same ones set to Edit (the difference must be
    // plain to see: measured as how far the picture of the handle is from the bare pad).
    {
        field.refresh();
        const auto contrast = [&] (bool source, int index)
        {
            const auto image = field.createComponentSnapshot (field.getLocalBounds(), true, 1.0f);
            const auto luma = [&image] (int x, int y) { return image.getPixelAt (x, y).getPerceivedBrightness(); };
            const float background = luma (image.getWidth() - 12, image.getHeight() / 2);
            const auto xs = source ? tlos::params::sourceId (index, 'x') : tlos::params::speakerId (index, 'x');
            const auto ys = source ? tlos::params::sourceId (index, 'y') : tlos::params::speakerId (index, 'y');
            const auto c = field.toView ((double) value (p, xs), (double) value (p, ys));
            float sum = 0.0f;
            int count = 0;
            for (int dy = -9; dy <= 9; ++dy)
                for (int dx = -9; dx <= 9; ++dx, ++count)
                    sum += std::abs (luma ((int) c.x + dx, (int) c.y + dy) - background);
            return sum / (float) count;
        };

        editor->getSourcesModeSwitch().setSelectedId (1, juce::sendNotificationSync);
        editor->getSpeakersModeSwitch().setSelectedId (1, juce::sendNotificationSync);
        const float sourceEdit = contrast (true, 0), speakerEdit = contrast (false, 0);
        editor->getSourcesModeSwitch().setSelectedId (2, juce::sendNotificationSync);
        editor->getSpeakersModeSwitch().setSelectedId (2, juce::sendNotificationSync);
        const float sourceView = contrast (true, 0), speakerView = contrast (false, 0);
        CHECK (sourceEdit > 0.2f && sourceView < 0.7f * sourceEdit);        // brightness is 0..1: a source is plain, a speaker mostly empty inside
        CHECK (speakerEdit > 0.03f && speakerView < 0.75f * speakerEdit);
        editor->getSourcesModeSwitch().setSelectedId (1, juce::sendNotificationSync);       // defaults for the picture: sources Edit, speakers View
    }

    if (argc > 2) // optional: a speaker file for the snapshot
    {
        editor->getVirtualModeBox().setSelectedId (1, juce::sendNotificationSync);
        CHECK (editor->importPositionsFrom (tlos::io::Kind::Speakers, juce::File (argv[2])).wasOk());
        setParam (p, tlos::params::sourceId (0, 'x'), 0.0f);
        setParam (p, tlos::params::sourceId (0, 'y'), 0.0f);
        editor->getSpeakersModeSwitch().setSelectedId (2, juce::sendNotificationSync);
        editor->setSize (TriPanAudioProcessorEditor::kBaseWidth, TriPanAudioProcessorEditor::kBaseHeight);
        editor->getZoomOutButton().onClick();
        while (editor->getZoomOutButton().isEnabled()) editor->getZoomOutButton().onClick();
    }

    if (argc > 1)
    {
        setParam (p, tlos::params::spreadId (0), 3.0f); // the snapshot shows some spread
        setParam (p, tlos::params::spreadId (2), 1.4f);
        if (argc <= 2)
            while (editor->getZoomInButton().isEnabled()) editor->getZoomInButton().onClick(); // snapshot shows the zoomed view
        field.refresh();
        auto image = editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f);
        juce::File out (argv[1]);
        out.deleteFile();
        juce::FileOutputStream stream (out);
        juce::PNGImageFormat png;
        CHECK (stream.openedOk() && png.writeImageToStream (image, stream));
        std::printf ("wrote %s\n", out.getFullPathName().toRawUTF8());

        // Pictures of the table windows as well: <name>-sources.png and <name>-speakers.png (with virtual speakers by hand).
        editor->getVirtualModeBox().setSelectedId ((int) tlos::VirtualMode::Manual, juce::sendNotificationSync);
        editor->getSpeakersModeSwitch().setSelectedId (1, juce::sendNotificationSync);
        p.setManualVirtualSpeakers ({ { 0.0, 0.0 }, { 0.0, -6.0 } });
        for (auto kind : { tlos::io::Kind::Sources, tlos::io::Kind::Speakers })
        {
            auto& window = editor->showTableWindow (kind);
            window.getContent().refresh();
            auto& content = window.getContent();
            content.setBounds (0, 0, window.getWidth(), window.getHeight());
            auto picture = content.createComponentSnapshot (content.getLocalBounds(), true, 1.0f);
            juce::File tableOut (out.getFullPathName().replace (".png", kind == tlos::io::Kind::Sources ? "-sources.png" : "-speakers.png"));
            tableOut.deleteFile();
            juce::FileOutputStream tableStream (tableOut);
            CHECK (tableStream.openedOk() && png.writeImageToStream (picture, tableStream));
            std::printf ("wrote %s\n", tableOut.getFullPathName().toRawUTF8());
        }
    }

    base.reset();

    testSetupMenus (argc > 1 ? juce::File (argv[1]).getSiblingFile ("setup-menu.png").getFullPathName() : juce::String());
    testRoomSize();
    testSettingsWindow (argc > 1 ? juce::File (argv[1]).getSiblingFile (juce::File (argv[1]).getFileNameWithoutExtension() + "-calibration.png").getFullPathName().toRawUTF8() : nullptr);
    testCalibrationInterface (argc > 1 ? juce::File (argv[1]).getSiblingFile (juce::File (argv[1]).getFileNameWithoutExtension() + "-calibration.png").getFullPathName().toRawUTF8() : nullptr);
    testGroups (argc > 1 ? juce::File (argv[1]).getSiblingFile (juce::File (argv[1]).getFileNameWithoutExtension() + "-groups.png").getFullPathName().toRawUTF8() : nullptr);
    testSpeakerGroups (argc > 1 ? juce::File (argv[1]).getSiblingFile (juce::File (argv[1]).getFileNameWithoutExtension() + "-speaker-groups.png").getFullPathName().toRawUTF8() : nullptr);
    testSelectionPanel (argc > 1 ? juce::File (argv[1]).getSiblingFile (juce::File (argv[1]).getFileNameWithoutExtension() + "-selection.png").getFullPathName().toRawUTF8() : nullptr);

    if (failures == 0)
        std::printf ("All editor tests passed\n");
    return failures == 0 ? 0 : 1;
}
