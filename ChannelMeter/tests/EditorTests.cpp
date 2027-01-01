// SPDX-FileCopyrightText: 2026 Trond Lossius
// SPDX-License-Identifier: AGPL-3.0-or-later

/** @file EditorTests.cpp
    @brief ChannelMeter's window; with a path argument it also writes a PNG picture of it. */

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

/** Gives a processor a track. @param p  The processor. @param channels  In and out. */
static void configure (ChannelMeterAudioProcessor& p, int channels)
{
    juce::AudioProcessor::BusesLayout layout;
    layout.inputBuses.add (juce::AudioChannelSet::discreteChannels (channels));
    layout.outputBuses.add (juce::AudioChannelSet::discreteChannels (channels));
    CHECK (p.setBusesLayout (layout));
    p.setPlayConfigDetails (channels, channels, 48000.0, 480);
    p.prepareToPlay (48000.0, 480);
}

/** Runs the tests. @return 0 if every check passed, otherwise 1. */
int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI juceInit;
    using E = ChannelMeterAudioProcessorEditor;
    ChannelMeterAudioProcessor p;
    configure (p, 16);
    std::unique_ptr<juce::AudioProcessorEditor> base (p.createEditor());
    auto& editor = dynamic_cast<E&> (*base);
    auto& meters = editor.getMeters();
    CHECK (! meters.getTooltip().isEmpty());

    juce::StringArray takers;
    tlos::test::findFocusTakers (editor, takers);
    CHECK (takers.isEmpty());

    auto* link = tlos::test::findAuthorLink (editor);
    CHECK (link != nullptr && link->getX() == E::kMargin && link->getBottom() > editor.getHeight() - 16);

    // Levels: the bar falls, the held peak stays until a click.
    juce::MidiBuffer midi;
    juce::AudioBuffer<float> audio (16, 480);
    audio.clear();
    audio.setSample (2, 0, 1.0f);
    p.processBlock (audio, midi);
    editor.refresh();
    CHECK (juce::exactlyEqual (meters.getLevel (2), 1.0f) && juce::exactlyEqual (meters.getHeld (2), 1.0f));
    CHECK (juce::exactlyEqual (meters.getLevel (1), 0.0f) && juce::exactlyEqual (meters.getHeld (1), 0.0f));
    for (int i = 0; i < 30; ++i)
        editor.refresh();
    CHECK (meters.getLevel (2) < 0.1f && juce::exactlyEqual (meters.getHeld (2), 1.0f));
    if (argc > 1)
    {
        for (int ch = 0; ch < 16; ++ch)
            audio.setSample (ch, 0, juce::Decibels::decibelsToGain (-2.0f - 2.5f * (float) ch));
        p.processBlock (audio, midi);
        editor.refresh();
        const juce::File file (argv[1]);
        file.deleteFile();
        juce::FileOutputStream stream (file);
        juce::PNGImageFormat png;
        CHECK (stream.openedOk() && png.writeImageToStream (editor.createComponentSnapshot (editor.getLocalBounds()), stream));
    }
    meters.clearPeaks();
    editor.refresh();
    CHECK (juce::exactlyEqual (meters.getHeld (2), 0.0f));

    // The window follows the track: groups of eight, up to 32 in a row.
    const auto channels = [&] (int n)
    {
        configure (p, n);
        editor.refresh();
    };
    const auto x = [&meters] (int ch) { return meters.getColumn (ch).getX(); };
    const int height = editor.getHeight();
    CHECK (editor.getWidth() == 2 * E::kMargin + E::kScaleWidth + 16 * E::kStripWidth + E::kGroupGap);
    CHECK (x (7) - x (6) == E::kStripWidth && x (8) - x (7) == E::kStripWidth + E::kGroupGap);
    channels (2);
    CHECK (editor.getWidth() == E::kMinWidth && editor.getHeight() == height);
    channels (32);
    const int wide = editor.getWidth();
    CHECK (editor.getHeight() == height && meters.getColumn (31).getY() == meters.getColumn (0).getY());
    channels (48);
    CHECK (editor.getWidth() == wide && x (32) == x (0) && meters.getColumn (32).getY() == meters.getColumn (0).getBottom() + E::kBankGap);
    CHECK (editor.getHeight() == height + E::kStripHeight + E::kBankGap);

    if (failures == 0)
        std::printf ("All editor tests passed\n");
    return failures == 0 ? 0 : 1;
}
