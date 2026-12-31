// SPDX-FileCopyrightText: 2026 Trond Lossius
// SPDX-License-Identifier: AGPL-3.0-or-later

/** @file EditorTests.cpp
    @brief ChannelCheck's window; with a path argument it also writes PNG pictures of it. */

#include "PluginEditor.h"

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

    // T, M and S.
    editor.getRow (2).getTestButton().onClick();
    a.clear();
    back.processBlock (a, midi);
    editor.refresh();
    CHECK (back.getTestChannel() == 2 && editor.getRow (2).getTestButton().getToggleState());
    editor.getRow (2).getTestButton().onClick();
    back.processBlock (a, midi);
    CHECK (back.getTestChannel() == -1);
    editor.getRow (0).getMuteButton().onClick();
    editor.refresh();
    CHECK (editor.getRow (0).getMuteButton().getToggleState() && editor.getNotice().contains ("1 muted"));
    editor.getRow (0).getMuteButton().onClick();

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
        back.processBlock (moved, midi);
    }
    editor.refresh();
    CHECK (editor.getRow (1).getCameFrom() == "3" && editor.getRow (2).getCameFrom() == "2" && editor.getRow (0).getCameFrom() == "1");
    CHECK (editor.getTestAllButton().getButtonText() == "Test all");
    CHECK (editor.getRow (7).isVisible() && ! editor.getRow (8).isVisible());

    // The window follows the track's channel count, up to the rows it opens with.
    const auto heightFor = [] (int rows)
    {
        using E = ChannelCheckAudioProcessorEditor;
        return E::kHeaderHeight + rows * ChannelRow::kHeight + 8 + E::kHelpHeight + E::kMargin;
    };
    CHECK (editor.getHeight() == heightFor (8));
    const auto channels = [&back] (int n)
    {
        juce::AudioProcessor::BusesLayout layout;
        layout.inputBuses.add (juce::AudioChannelSet::discreteChannels (n));
        layout.outputBuses.add (juce::AudioChannelSet::discreteChannels (n));
        CHECK (back.setBusesLayout (layout));
    };
    for (const auto& [count, rows] : { std::pair { 2, 2 }, { 12, 12 }, { 32, ChannelCheckAudioProcessorEditor::kRowsAtStart } })
    {
        channels (count);
        editor.refresh();
        CHECK (editor.getHeight() == heightFor (rows));
    }
    editor.setSize (editor.getWidth(), heightFor (20));   // dragged by hand: stays until the count changes
    editor.refresh();
    CHECK (editor.getHeight() == heightFor (20));
    channels (8);
    editor.refresh();
    CHECK (editor.getHeight() == heightFor (8));

    editor.getHelpBar().getButton().onClick();
    CHECK (editor.getHelpBar().isOn() && back.getShowHints());

    if (argc > 1)
        snapshot (editor, juce::File (argv[1]));

    if (failures == 0)
        std::printf ("All editor tests passed\n");
    return failures == 0 ? 0 : 1;
}
