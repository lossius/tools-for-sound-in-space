// SPDX-FileCopyrightText: 2026 Trond Lossius
// SPDX-License-Identifier: AGPL-3.0-or-later

/** @file EditorTests.cpp
    @brief ChannelCheck's window; with a path argument it also writes PNG pictures of it. */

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

namespace
{
/** Writes a picture of a component. */
void snapshot (juce::Component& component, const juce::File& file)
{
    file.deleteFile();
    juce::FileOutputStream stream (file);
    juce::PNGImageFormat png;
    CHECK (stream.openedOk() && png.writeImageToStream (component.createComponentSnapshot (component.getLocalBounds()), stream));
}

/** Gives the processor eight channels in and out. */
void configure (ChannelCheckAudioProcessor& p)
{
    juce::AudioProcessor::BusesLayout layout;
    layout.inputBuses.add (juce::AudioChannelSet::discreteChannels (8));
    layout.outputBuses.add (juce::AudioChannelSet::discreteChannels (8));
    CHECK (p.setBusesLayout (layout));
    p.setPlayConfigDetails (8, 8, 48000.0, 480);
    p.prepareToPlay (48000.0, 480);
}
}

/** Runs the tests. @return 0 if every check passed, otherwise 1. */
int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI juceInit;
    using Role = ChannelCheckAudioProcessor::Role;
    ChannelCheckAudioProcessor send, back;
    configure (send);
    configure (back);
    std::unique_ptr<juce::AudioProcessorEditor> base (back.createEditor());
    auto& editor = dynamic_cast<ChannelCheckAudioProcessorEditor&> (*base);
    juce::MidiBuffer midi;
    juce::AudioBuffer<float> a (8, 480);

    CHECK (editor.getHostLayoutLabel().getText() == back.getHostLayoutText());
    CHECK (editor.getHostLayoutLabel().getTooltip() == back.getHostLayoutExplanation());

    // No button or menu keeps the keyboard, so Return can't press one again.
    {
        juce::StringArray takers;
        tlos::test::findFocusTakers (editor, takers);
        if (! takers.isEmpty())
            std::printf ("%s\n", takers.joinIntoString ("\n").toRawUTF8());
        CHECK (takers.isEmpty());
    }

    // The author's name, in the lower left corner.
    auto* link = tlos::test::findAuthorLink (editor);
    CHECK (link != nullptr && link->getButtonText() == "Trond Lossius" && link->getX() == ChannelCheckAudioProcessorEditor::kMargin
           && link->getBottom() > editor.getHeight() - 16 && link->getY() >= editor.getHelpBar().getBottom());

    // T, M and S.
    editor.getStrip (2).getTestButton().onClick();
    a.clear();
    back.processBlock (a, midi);
    editor.refresh();
    CHECK (back.getTestChannel() == 2 && editor.getStrip (2).getTestButton().getToggleState());
    editor.getStrip (2).getTestButton().onClick();
    back.processBlock (a, midi);
    CHECK (back.getTestChannel() == -1);
    editor.getStrip (0).getMuteButton().onClick();
    editor.refresh();
    CHECK (editor.getStrip (0).getMuteButton().getToggleState() && editor.getNotice().contains ("1 muted"));
    editor.getStrip (0).getMuteButton().onClick();

    // A Return finds the only Send and shows where its channels arrive.
    send.setRole (Role::Send);
    editor.getRoleSwitch().setSelectedId (3);
    CHECK (back.getRole() == Role::Return && editor.getSenderMenu().isVisible() && editor.getSenderMenu().getNumItems() == 1);
    editor.getTestAllButton().onClick();
    for (int block = 0; block < 1500; ++block)
    {
        a.clear();
        send.processBlock (a, midi);
        juce::AudioBuffer<float> moved (8, 480);
        for (int ch = 0; ch < 8; ++ch)
            moved.copyFrom (ch == 1 ? 2 : ch == 2 ? 1 : ch, 0, a, ch, 0, 480);
        if (block > 1100 && block < 1110)
            editor.refresh();
        moved.addFrom (3, 0, a, 4, 0, 480, 0.2f);   // some of channel 5 also arrives on 4
        back.processBlock (moved, midi);
    }
    editor.refresh();
    CHECK (editor.getStrip (1).getCameFrom() == "3" && editor.getStrip (2).getCameFrom() == "2" && editor.getStrip (0).getCameFrom() == "1");
    CHECK (editor.getStrip (3).getCameFrom() == "4+");
    CHECK (editor.getStrip (3).getSources().contains ("4  (0 dB)") && editor.getStrip (3).getSources().contains ("5  (-14 dB)"));
    CHECK (! editor.getSourcesCard().isVisible() && ! back.getShowHints());
    editor.showSources (3);
    CHECK (editor.getSourcesCard().isVisible());   // without Hints
    if (argc > 1)
        snapshot (editor, juce::File (argv[1]).getSiblingFile ("check-from.png"));
    editor.showSources (-1);
    CHECK (! editor.getSourcesCard().isVisible());
    CHECK (editor.getTestAllButton().getButtonText() == "Test all");
    CHECK (editor.getStrip (7).isVisible() && ! editor.getStrip (8).isVisible());

    // The window follows the track's channel count: one row up to 32 channels, two above.
    const auto channels = [&back, &editor] (int n)
    {
        juce::AudioProcessor::BusesLayout layout;
        layout.inputBuses.add (juce::AudioChannelSet::discreteChannels (n));
        layout.outputBuses.add (juce::AudioChannelSet::discreteChannels (n));
        CHECK (back.setBusesLayout (layout));
        editor.refresh();
    };
    using E = ChannelCheckAudioProcessorEditor;
    const auto step = [&editor] (int i) { return editor.getStrip (i).getX() - editor.getStrip (i - 1).getX(); };
    channels (8);
    const int height = editor.getHeight(), width = editor.getWidth();
    CHECK (width == E::kMinWidth);
    channels (16);
    CHECK (editor.getHeight() == height && editor.getWidth() == 2 * E::kMargin + E::kScaleWidth + 16 * ChannelStrip::kWidth + E::kGroupGap);
    CHECK (step (7) == ChannelStrip::kWidth && step (8) == ChannelStrip::kWidth + E::kGroupGap);
    channels (32);
    CHECK (editor.getHeight() == height && editor.getStrip (31).getY() == editor.getStrip (0).getY());
    const int wide = editor.getWidth();
    channels (48);
    CHECK (editor.getWidth() == wide && editor.getStrip (32).getX() == editor.getStrip (0).getX()
           && editor.getStrip (32).getY() == editor.getStrip (0).getBottom() + E::kBankGap);
    CHECK (editor.getHeight() == height + editor.getStrip (0).getHeight() + E::kBankGap);
    channels (8);

    // M, S and, a little apart, T.
    auto& strip = editor.getStrip (0);
    CHECK (strip.getSoloButton().getY() > strip.getMuteButton().getY());
    CHECK (strip.getTestButton().getY() - strip.getSoloButton().getY() > strip.getSoloButton().getY() - strip.getMuteButton().getY());

    // Outside Return there is no row for source numbers.
    const int returnHeight = editor.getHeight();
    editor.getRoleSwitch().setSelectedId (1);
    CHECK (editor.getHeight() == returnHeight - ChannelStrip::kCameHeight);
    editor.getRoleSwitch().setSelectedId (3);

    // A gradient fixed to the scale.
    const auto at = [] (float db) { return ChannelStrip::colourAt (db); };
    CHECK (at (-60.0f) == at (-24.0f) && at (-3.0f) == at (0.0f));
    CHECK (at (-12.0f) != at (-24.0f) && at (-6.0f) != at (-12.0f) && at (-3.0f) != at (-6.0f));
    CHECK (at (-18.0f) != at (-24.0f) && at (-18.0f) != at (-12.0f));

    editor.getHelpBar().getButton().onClick();
    CHECK (editor.getHelpBar().isOn() && back.getShowHints());

    if (argc > 1)
    {
        snapshot (editor, juce::File (argv[1]));
        channels (32);
        snapshot (editor, juce::File (argv[1]).getSiblingFile ("check32.png"));
    }

    if (failures == 0)
        std::printf ("All editor tests passed\n");
    return failures == 0 ? 0 : 1;
}
