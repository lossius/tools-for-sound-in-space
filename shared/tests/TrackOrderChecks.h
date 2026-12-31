// SPDX-FileCopyrightText: 2026 Trond Lossius
// SPDX-License-Identifier: AGPL-3.0-or-later

/** @file TrackOrderChecks.h
    @brief A check of the processor tests: channel N of the plug-in is channel N of the track, also where JUCE moves channels. */

#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "tlos/TestSignal.h"

#include <cstdio>

namespace tlos::test
{
/** Runs a panner as a VST3 on a 7.1.4 track. JUCE hands such a plug-in the track's channels 5 to 12 in its own order: track channel 5 is
    channel 11 of the buffer, track channel 6 channel 12.
    @return The number of failed checks (each is printed). */
template <typename Processor>
int checkTrackChannels()
{
    using Set = juce::AudioChannelSet;
    int failed = 0;
    const auto expect = [&failed] (bool ok, const char* what)
    {
        if (! ok)
        {
            std::printf ("FAIL track channels: %s\n", what);
            ++failed;
        }
    };

    juce::AudioProcessor::setTypeOfNextNewPlugin (juce::AudioProcessor::wrapperType_VST3);
    Processor p;
    juce::AudioProcessor::setTypeOfNextNewPlugin (juce::AudioProcessor::wrapperType_Undefined);

    juce::AudioProcessor::BusesLayout layout;
    layout.inputBuses.add (Set::create7point1point4());
    layout.outputBuses.add (Set::create7point1point4());
    expect (p.setBusesLayout (layout), "layout refused");

    constexpr int blockSize = 4800;
    p.setRateAndBufferSizeDetails (48000.0, blockSize);
    p.prepareToPlay (48000.0, blockSize);
    p.resetLayoutToRings();

    const auto set = [&p] (const juce::String& id, float value)
    {
        auto* parameter = p.getValueTreeState().getParameter (id);
        parameter->setValueNotifyingHost (parameter->convertTo0to1 (value));
    };
    const auto get = [&p] (const juce::String& id) { return p.getValueTreeState().getRawParameterValue (id)->load(); };

    // Source 6 sits on speaker 5.
    set ("src6x", get ("spk5x"));
    set ("src6y", get ("spk5y"));
    p.refreshLayout();

    juce::AudioBuffer<float> audio (12, blockSize);
    juce::MidiBuffer midi;
    const auto loudest = [&audio]
    {
        int best = 0;
        for (int ch = 1; ch < audio.getNumChannels(); ++ch)
            if (audio.getRMSLevel (ch, 0, audio.getNumSamples()) > audio.getRMSLevel (best, 0, audio.getNumSamples()))
                best = ch;
        return best;
    };

    // Track channel 6 in (buffer channel 12): the panning of source 6, loudest on speaker 5, which is track channel 5 (buffer channel 11).
    for (int block = 0; block < 2; ++block)
    {
        audio.clear();
        for (int i = 0; i < blockSize; ++i)
            audio.setSample (11, i, (i % 2 == 0) ? 0.5f : -0.5f);
        p.processBlock (audio, midi);
    }
    expect (loudest() == 10 && audio.getRMSLevel (10, 0, blockSize) > 0.01f, "source 6 on speaker 5 does not come out on track channel 5");
    expect (p.takeInputPeak (5) > 0.4f && p.takeInputPeak (11) == 0.0f, "the input meter is not that of source 6");
    expect (p.takeOutputPeak (4) > 0.01f, "the output meter of speaker 5 is silent");

    // The test signal of speaker 5.
    audio.clear();
    p.processBlock (audio, midi);
    for (int i = 0; i < 12; ++i)
        p.takeOutputPeak (i);
    p.setTestSignal ({ TestTarget::Kind::Speaker, 4 });
    audio.clear();
    p.processBlock (audio, midi);
    expect (loudest() == 10 && audio.getRMSLevel (10, 0, blockSize) > 0.01f, "the test signal of speaker 5 is not on track channel 5");
    for (int ch = 0; ch < 12; ++ch)
        expect (ch == 10 || audio.getMagnitude (ch, 0, blockSize) < 1.0e-6f, "the test signal leaks to another channel");
    expect (p.takeOutputPeak (4) > 0.01f && p.takeOutputPeak (10) == 0.0f, "the test signal shows on the wrong meter");

    return failed;
}
}
