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

/** Runs the tests. @return 0 if every check passed, otherwise 1. */
int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI juceInit;
    constexpr int k714 = 4;
    Processor p;
    configure (p, 12);
    std::unique_ptr<juce::AudioProcessorEditor> base (p.createEditor());
    auto& editor = dynamic_cast<Editor&> (*base);

    auto* link = tlos::test::findAuthorLink (editor);
    CHECK (link != nullptr && link->getX() == Editor::kMargin && link->getBottom() > editor.getHeight() - 16
           && link->getY() >= editor.getHelpBar().getBottom());

    // Rows are listed by input: input, speaker, output.
    const auto row = [&editor] (int input) { return editor.getRowText (input - 1); };
    const auto text = [] (const char* utf8) { return juce::String::fromUTF8 (utf8); };
    CHECK (row (7) == text ("7  \xe2\x86\x92 7"));   // no format's label yet: 5.1 has six channels
    editor.getFormatMenu().setSelectedId (k714 + 1, juce::sendNotificationSync);
    CHECK (editor.getFromMenu().getNumItems() == 4 && editor.getToMenu().getNumItems() == 4);
    CHECK (row (7) == text ("7  Lrs \xe2\x86\x92 7"));
    editor.getFromMenu().setSelectedId (2, juce::sendNotificationSync);
    CHECK (row (11) == text ("11  Lrs \xe2\x86\x92 7"));
    CHECK (row (7) != text ("7  Lrs \xe2\x86\x92 7"));
    editor.getSwapButton().onClick();
    CHECK (editor.getFromMenu().getSelectedId() == 1 && editor.getToMenu().getSelectedId() == 2);
    CHECK (row (7) == text ("7  Lrs \xe2\x86\x92 11"));

    // Groups of eight side by side, at most three across.
    const auto at = [&editor] (int input) { return editor.getRowBounds (input - 1); };
    CHECK (at (2).getX() == at (1).getX() && at (2).getY() == at (1).getBottom() && Editor::kRowHeight <= 20);
    CHECK (at (9).getY() == at (1).getY() && at (9).getX() == at (1).getX() + Editor::kBlockWidth);
    CHECK (editor.getNotice().isEmpty() && ! editor.getOutputMenu (0).isVisible());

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
    CHECK (editor.getOutputMenu (0).isVisible() && ! editor.getFromMenu().isVisible() && ! editor.getToMenu().isVisible());
    editor.getOutputMenu (0).setSelectedId (3, juce::sendNotificationSync);   // input 1 to output 3, and 3 to 1
    CHECK (editor.getOutputMenu (0).getSelectedId() == 3 && editor.getOutputMenu (2).getSelectedId() == 1);
    CHECK (editor.getOutputMenu (0).findColour (juce::ComboBox::textColourId) == tlos::colours::soloOn
           && editor.getOutputMenu (1).findColour (juce::ComboBox::textColourId) != tlos::colours::soloOn);

    if (argc > 1)
    {
        const auto file = juce::File (argv[1]).getSiblingFile ("order-custom.png");
        file.deleteFile();
        juce::FileOutputStream stream (file);
        juce::PNGImageFormat png;
        CHECK (stream.openedOk() && png.writeImageToStream (editor.createComponentSnapshot (editor.getLocalBounds()), stream));
    }

    // Too few channels.
    editor.getFormatMenu().setSelectedId (k714 + 1, juce::sendNotificationSync);
    configure (p, 8);
    editor.refresh();
    CHECK (editor.getNotice().contains ("needs 12"));

    // The height follows the track: up to 24 channels in one row of blocks, then more underneath.
    const auto heightWith = [&] (int channels)
    {
        configure (p, channels);
        editor.refresh();
        return editor.getHeight();
    };
    const int eight = heightWith (8);
    CHECK (heightWith (16) == eight && heightWith (24) == eight && editor.getWidth() == Editor::kWidth);
    CHECK (heightWith (32) == eight + 8 * Editor::kRowHeight + Editor::kCaptionHeight + Editor::kBlockGap);
    CHECK (at (25).getX() == at (1).getX() && at (25).getY() > at (8).getBottom());
    CHECK (heightWith (2) == eight - 6 * Editor::kRowHeight);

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
