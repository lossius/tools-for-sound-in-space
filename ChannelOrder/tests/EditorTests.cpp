// SPDX-FileCopyrightText: 2026 Trond Lossius
// SPDX-License-Identifier: AGPL-3.0-or-later

/** @file EditorTests.cpp
    @brief ChannelOrder's window; with a path argument it also writes a PNG picture of it. */

#include "PluginEditor.h"
#include "../../shared/tests/HelpChecks.h"

#include <cstdio>

static int failures = 0;   ///< Number of failed checks.

/** Counts and prints a failed condition, and carries on with the next check. */
#define CHECK(cond)                                                          \
    do {                                                                     \
        if (! (cond)) {                                                      \
            std::printf ("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond);     \
            ++failures;                                                      \
        }                                                                    \
    } while (false)

using Processor = ChannelOrderAudioProcessor;        ///< The processor.
using Editor = ChannelOrderAudioProcessorEditor;     ///< The window under test.

/** Gives a processor a track. @param p  The processor. @param channels  In and out. */
static void configure (Processor& p, int channels)
{
    juce::AudioProcessor::BusesLayout layout;
    layout.inputBuses.add (juce::AudioChannelSet::discreteChannels (channels));
    layout.outputBuses.add (juce::AudioChannelSet::discreteChannels (channels));
    CHECK (p.setBusesLayout (layout));
    p.prepareToPlay (48000.0, 480);
}

/** @return The height that shows a number of rows. @param rows  The rows. */
static int heightFor (int rows)
{
    return Editor::kHeaderHeight + rows * Editor::kRowHeight + 8 + Editor::kHelpHeight + Editor::kMargin;
}

/** Runs the tests. @return 0 if every check passed, otherwise 1. */
int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI juceInit;
    constexpr int k714 = 4;
    Processor p;
    configure (p, 12);
    std::unique_ptr<juce::AudioProcessorEditor> base (p.createEditor());
    auto& editor = dynamic_cast<Editor&> (*base);

    CHECK (editor.getRowText (6) == juce::String::fromUTF8 ("7  \xe2\x86\x92 7"));   // no format's label yet: 5.1 has six channels
    editor.getFormatMenu().setSelectedId (k714 + 1, juce::sendNotificationSync);
    CHECK (editor.getFromMenu().getNumItems() == 4 && editor.getToMenu().getNumItems() == 4);
    CHECK (editor.getRowText (6) == juce::String::fromUTF8 ("7  Lrs \xe2\x86\x92 7"));
    editor.getFromMenu().setSelectedId (2, juce::sendNotificationSync);
    CHECK (editor.getRowText (6) == juce::String::fromUTF8 ("11  Lrs \xe2\x86\x92 7"));
    editor.getSwapButton().onClick();
    CHECK (editor.getFromMenu().getSelectedId() == 1 && editor.getToMenu().getSelectedId() == 2);
    CHECK (editor.getNotice().isEmpty() && ! editor.getInputMenu (0).isVisible());

    juce::StringArray missing;
    tlos::test::findUnexplained (editor, &editor, nullptr, missing);
    if (! missing.isEmpty())
        std::printf ("no explanation: %s\n", missing.joinIntoString ("\n").toRawUTF8());
    CHECK (missing.isEmpty());

    if (argc > 1)
    {
        const juce::File file (argv[1]);
        file.deleteFile();
        juce::FileOutputStream stream (file);
        juce::PNGImageFormat png;
        CHECK (stream.openedOk() && png.writeImageToStream (editor.createComponentSnapshot (editor.getLocalBounds()), stream));
    }

    // A custom order: a menu per row instead of From and To.
    editor.getFormatMenu().setSelectedId (Processor::customFormat() + 1, juce::sendNotificationSync);
    CHECK (editor.getInputMenu (0).isVisible() && ! editor.getFromMenu().isVisible() && ! editor.getToMenu().isVisible());
    editor.getInputMenu (0).setSelectedId (3, juce::sendNotificationSync);
    CHECK (editor.getInputMenu (0).getSelectedId() == 3 && editor.getInputMenu (2).getSelectedId() == 1);

    // Too few channels.
    editor.getFormatMenu().setSelectedId (k714 + 1, juce::sendNotificationSync);
    configure (p, 8);
    editor.refresh();
    CHECK (editor.getNotice().contains ("needs 12"));

    // The height follows the track.
    for (const auto& [channels, rows] : { std::pair { 2, 2 }, { 12, 12 }, { 32, Editor::kRowsAtStart } })
    {
        configure (p, channels);
        editor.refresh();
        CHECK (editor.getHeight() == heightFor (rows));
    }

    // As After everything is read-only, and it says what it follows.
    Processor before;
    configure (before, 12);
    before.setRole (Processor::Role::Before);
    before.setFormat (k714);
    juce::MidiBuffer midi;
    juce::AudioBuffer<float> audio (12, 480);
    audio.clear();
    before.processBlock (audio, midi);
    configure (p, 16);
    editor.getRoleSwitch().setSelectedId (3);
    CHECK (p.getRole() == Processor::Role::After && editor.getBeforeMenu().isVisible());
    CHECK (! editor.getFormatMenu().isEnabled() && ! editor.getFromMenu().isEnabled() && ! editor.getToMenu().isEnabled() && ! editor.getSwapButton().isEnabled());
    CHECK (editor.getNotice().contains ("Follows") && editor.getNotice().contains ("another number of channels"));

    // A second Before does not take over; a fresh After between two says to choose.
    Processor second;
    configure (second, 12);
    second.setRole (Processor::Role::Before);
    editor.refresh();
    CHECK (editor.getNotice().contains ("Follows"));
    Processor fresh;
    configure (fresh, 12);
    fresh.setRole (Processor::Role::After);
    std::unique_ptr<juce::AudioProcessorEditor> other (fresh.createEditor());
    CHECK (dynamic_cast<Editor&> (*other).getNotice().contains ("Choose a Before"));

    editor.getHelpBar().getButton().onClick();
    CHECK (editor.getHelpBar().isOn() && p.getShowHints());

    if (failures == 0)
        std::printf ("All editor tests passed\n");
    return failures == 0 ? 0 : 1;
}
