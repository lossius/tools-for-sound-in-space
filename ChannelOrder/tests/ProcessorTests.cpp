// SPDX-FileCopyrightText: 2026 Trond Lossius
// SPDX-License-Identifier: AGPL-3.0-or-later

/** @file ProcessorTests.cpp
    @brief Offline tests of ChannelOrder's processor. */

#include "PluginProcessor.h"

#include <cmath>
#include <cstdio>
#include <vector>

using Processor = ChannelOrderAudioProcessor;   ///< The processor under test.

static int failures = 0;   ///< Number of failed checks.

/** Counts and prints a failed condition, and carries on with the next check. */
#define CHECK(cond)                                                          \
    do {                                                                     \
        if (! (cond)) {                                                      \
            std::printf ("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond);     \
            ++failures;                                                      \
        }                                                                    \
    } while (false)

constexpr int k51 = 0;       ///< Index of 5.1 among the formats.
constexpr int k714 = 4;      ///< Index of 7.1.4.
constexpr int kCustom = 7;   ///< Index of the custom order.

/** Gives the processor a track. @param p  The processor. @param channels  In and out. @param block  Prepared block size. */
static void configure (Processor& p, int channels, int block = 512)
{
    juce::AudioProcessor::BusesLayout layout;
    layout.inputBuses.add (juce::AudioChannelSet::discreteChannels (channels));
    layout.outputBuses.add (juce::AudioChannelSet::discreteChannels (channels));
    CHECK (p.setBusesLayout (layout));
    p.prepareToPlay (48000.0, block);
}

/** Sets a parameter. @param p  The processor. @param id  Its ID. @param value  In the parameter's units. */
static void set (Processor& p, const juce::String& id, float value)
{
    auto* parameter = p.getValueTreeState().getParameter (id);
    parameter->setValueNotifyingHost (parameter->convertTo0to1 (value));
}

/** @return A block in which channel c holds c + 1 throughout. @param channels  Count. @param samples  Length. */
static juce::AudioBuffer<float> numbered (int channels, int samples)
{
    juce::AudioBuffer<float> buffer (channels, samples);
    for (int c = 0; c < channels; ++c)
        for (int i = 0; i < samples; ++i)
            buffer.setSample (c, i, (float) (c + 1));
    return buffer;
}

/** Processes a block. @param p  The processor. @param buffer  Changed in place. */
static void process (Processor& p, juce::AudioBuffer<float>& buffer)
{
    juce::MidiBuffer midi;
    p.processBlock (buffer, midi);
}

/** @return The input channel heard on each output once any fade is over. @param p  The processor. */
static std::vector<int> heard (Processor& p)
{
    const int channels = p.getTotalNumInputChannels();
    juce::AudioBuffer<float> buffer;
    for (int block = 0; block < 5; ++block)
    {
        buffer = numbered (channels, 512);
        process (p, buffer);
    }
    std::vector<int> result;
    for (int c = 0; c < channels; ++c)
        result.push_back (juce::roundToInt (buffer.getSample (c, 511)) - 1);
    return result;
}

/** @return Whether every channel comes out where it went in. @param p  The processor. */
static bool unchanged (Processor& p)
{
    const auto result = heard (p);
    for (size_t c = 0; c < result.size(); ++c)
        if (result[c] != (int) c)
            return false;
    return true;
}

/** A new instance changes nothing; a chosen order moves channels by label; a narrow track passes through. */
static void testReordering()
{
    Processor p;
    configure (p, 12);
    CHECK (unchanged (p) && ! p.isTooNarrow());
    p.setFormat (k714);
    CHECK (unchanged (p));
    set (p, "from", 1);   // sides, tops, rears
    set (p, "to", 0);     // sides, rears, tops
    auto out = heard (p);
    CHECK (out[0] == 0 && out[6] == 10 && out[7] == 11 && out[8] == 6 && out[11] == 9);

    configure (p, 8);
    CHECK (p.isTooNarrow() && unchanged (p));
    configure (p, 16);
    out = heard (p);
    CHECK (! p.isTooNarrow() && out[6] == 10 && out[12] == 12 && out[15] == 15);

    set (p, "to", 7);   // beyond the format's list: the last order
    CHECK (channelorder::isPermutation (p.getMapping()));
    CHECK (p.getMapping() == channelorder::between (channelorder::formats()[k714].orders[1], channelorder::formats()[k714].orders[3]));

    p.setFormat (k51);
    CHECK (unchanged (p));   // a new format starts with its first order on both sides
}

/** A custom order is always a permutation, and one that does not fit the track passes through. */
static void testCustom()
{
    Processor p;
    configure (p, 4);
    p.setFormat (kCustom);
    CHECK (unchanged (p));
    p.assignCustom (0, 2);
    auto out = heard (p);
    CHECK (out[0] == 2 && out[2] == 0 && out[1] == 1);

    p.assignCustom (1, 20);   // an input the track does not have
    CHECK (p.isTooNarrow() && unchanged (p));
    p.assignCustom (1, 1);

    set (p, "map4", 3.0f);    // two outputs naming one input
    CHECK (p.getMapping() == channelorder::identity() && unchanged (p));
}

/** Order, format and custom map come back with the session. */
static void testState()
{
    Processor saved, restored;
    configure (saved, 12);
    configure (restored, 12);
    saved.setFormat (k714);
    set (saved, "from", 1);
    set (saved, "map1", 2.0f);
    set (saved, "map2", 1.0f);
    juce::MemoryBlock data;
    saved.getStateInformation (data);
    restored.setStateInformation (data.getData(), (int) data.getSize());
    CHECK (restored.getMapping() == saved.getMapping() && restored.getMapping() != channelorder::identity());
    set (restored, "format", (float) kCustom);
    CHECK (restored.getMapping()[0] == 1 && restored.getMapping()[1] == 0);
}

/** A change is cross-faded: no sample leaves the range of the two channels, and no step is a click. */
static void testFade()
{
    Processor p;
    configure (p, 4);
    p.setFormat (kCustom);
    heard (p);
    p.assignCustom (0, 3);   // output 1 goes from the value 1 to the value 4

    float previous = 1.0f, largestStep = 0.0f;
    bool inRange = true;
    for (int block = 0; block < 4; ++block)
    {
        auto buffer = numbered (4, 512);
        process (p, buffer);
        for (int i = 0; i < 512; ++i)
        {
            const float x = buffer.getSample (0, i);
            inRange = inRange && x >= 1.0f - 1.0e-5f && x <= 4.0f + 1.0e-5f;
            largestStep = std::max (largestStep, std::abs (x - previous));
            previous = x;
        }
    }
    CHECK (inRange && previous == 4.0f && largestStep < 3.0f / 960.0f * 1.01f);
}

/** A block longer than announced gives what the same audio in announced pieces gives. */
static void testLongBlock()
{
    Processor whole, pieces;
    for (auto* p : { &whole, &pieces })
    {
        configure (*p, 4, 64);
        p->setFormat (kCustom);
        auto first = numbered (4, 64);
        process (*p, first);
        p->assignCustom (0, 3);
    }
    auto a = numbered (4, 1500), b = numbered (4, 1500);
    process (whole, a);
    for (int start = 0; start < 1500; start += 64)
    {
        juce::AudioBuffer<float> piece (b.getArrayOfWritePointers(), 4, start, std::min (64, 1500 - start));
        process (pieces, piece);
    }
    bool same = true;
    for (int c = 0; c < 4; ++c)
        for (int i = 0; i < 1500; ++i)
            same = same && std::abs (a.getSample (c, i) - b.getSample (c, i)) < 1.0e-5f;
    CHECK (same && a.getSample (0, 1499) == 4.0f);
}

/** Runs the tests. @return 0 if all passed. */
int main()
{
    juce::ScopedJuceInitialiser_GUI gui;
    testReordering();
    testCustom();
    testState();
    testFade();
    testLongBlock();
    if (failures == 0)
        std::printf ("All tests passed\n");
    return failures == 0 ? 0 : 1;
}
