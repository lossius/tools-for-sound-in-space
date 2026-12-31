// SPDX-FileCopyrightText: 2026 Trond Lossius
// SPDX-License-Identifier: AGPL-3.0-or-later

/** @file ProcessorTests.cpp
    @brief ChannelMeter's processor. */

#include "PluginProcessor.h"

#include <cstdio>
#include <limits>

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
int main()
{
    juce::ScopedJuceInitialiser_GUI juceInit;
    ChannelMeterAudioProcessor p;
    CHECK (p.getParameters().isEmpty() && p.getLatencySamples() == 0);

    for (const int n : { 1, 2, 16, 64 })
        configure (p, n);
    juce::AudioProcessor::BusesLayout uneven;
    uneven.inputBuses.add (juce::AudioChannelSet::discreteChannels (4));
    uneven.outputBuses.add (juce::AudioChannelSet::discreteChannels (6));
    CHECK (! p.checkBusesLayoutSupported (uneven));

    configure (p, 4);
    juce::AudioBuffer<float> audio (4, 480), before (4, 480);
    audio.clear();
    audio.setSample (0, 10, 0.5f);
    audio.setSample (2, 20, -0.8f);
    audio.setSample (3, 5, std::numeric_limits<float>::infinity());
    before.makeCopyOf (audio);
    juce::MidiBuffer midi;
    p.processBlock (audio, midi);
    for (int ch = 0; ch < 4; ++ch)
        for (int i = 0; i < 480; ++i)
            CHECK (juce::exactlyEqual (audio.getSample (ch, i), before.getSample (ch, i)));   // untouched

    CHECK (juce::exactlyEqual (p.takePeak (0), 0.5f) && juce::exactlyEqual (p.takePeak (2), 0.8f));
    CHECK (juce::exactlyEqual (p.takePeak (1), 0.0f) && juce::exactlyEqual (p.takePeak (3), 0.0f));
    CHECK (juce::exactlyEqual (p.takePeak (0), 0.0f));              // taken
    CHECK (juce::exactlyEqual (p.getHeldPeak (0), 0.5f));           // still held
    audio.clear();
    audio.setSample (0, 0, 0.25f);
    p.processBlockBypassed (audio, midi);                           // bypassed, it still measures
    CHECK (juce::exactlyEqual (p.takePeak (0), 0.25f) && juce::exactlyEqual (p.getHeldPeak (0), 0.5f));
    p.clearHeldPeaks();
    CHECK (juce::exactlyEqual (p.getHeldPeak (0), 0.0f) && juce::exactlyEqual (p.getHeldPeak (2), 0.0f));

    if (failures == 0)
        std::printf ("All processor tests passed\n");
    return failures == 0 ? 0 : 1;
}
