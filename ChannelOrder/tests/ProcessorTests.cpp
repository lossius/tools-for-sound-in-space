// SPDX-FileCopyrightText: 2026 Trond Lossius
// SPDX-License-Identifier: AGPL-3.0-or-later

/** @file ProcessorTests.cpp
    @brief Offline tests of ChannelOrder's processor. */

#include "PluginProcessor.h"
#include "tlos/TrackChannels.h"

#include <juce_audio_processors_headless/format_types/juce_VST3Headers.h>
#include <juce_audio_processors_headless/format_types/juce_VST3Utilities.h>
#include <juce_audio_processors_headless/format_types/juce_VST3Common.h>

#if JUCE_MAC
 #include <CoreAudio/CoreAudioTypes.h>
 #include <juce_audio_basics/native/juce_CoreAudioLayouts_mac.h>
#endif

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

using Role = Processor::Role;   ///< What an instance does in a pair.

/** @return What two instances in series put on each output. @param first  Before. @param second  After. */
static std::vector<int> through (Processor& first, Processor& second)
{
    const int channels = first.getTotalNumInputChannels();
    juce::AudioBuffer<float> buffer;
    for (int block = 0; block < 6; ++block)
    {
        buffer = numbered (channels, 512);
        process (first, buffer);
        process (second, buffer);
    }
    std::vector<int> result;
    for (int c = 0; c < channels; ++c)
        result.push_back (juce::roundToInt (buffer.getSample (c, 511)) - 1);
    return result;
}

/** @return 0, 1, 2 ... @param channels  How many. */
static std::vector<int> straight (int channels)
{
    std::vector<int> result;
    for (int c = 0; c < channels; ++c)
        result.push_back (c);
    return result;
}

/** Makes a Before with 7.1.4 from sides-tops-rears to sides-rears-tops. @param p  The processor. */
static void makeBefore (Processor& p)
{
    configure (p, 12);
    p.setRole (Role::Before);
    p.setFormat (k714);
    set (p, "from", 1);
}

/** An After undoes its Before and follows it, with and without the Before there. */
static void testPair()
{
    Processor after;
    configure (after, 12);
    after.setRole (Role::After);
    juce::MemoryBlock data;
    {
        Processor before;
        makeBefore (before);
        CHECK (through (before, after) == straight (12));
        CHECK (after.getFollowed() != 0 && after.getMapping() == channelorder::inverse (before.getMapping()));
        CHECK (after.getMapping() != channelorder::identity() && ! after.channelCountsDiffer());

        set (before, "from", 2);   // a change of the Before is followed
        CHECK (through (before, after) == straight (12));
        after.getStateInformation (data);

        juce::MidiBuffer midi;
        auto buffer = numbered (12, 512);
        before.processBlockBypassed (buffer, midi);
        CHECK (after.isFollowedBypassed() && unchanged (after));
        CHECK (through (before, after) == straight (12) && ! after.isFollowedBypassed());

        const auto undo = after.getMapping();
        configure (before, 16);
        through (before, before);
        CHECK (after.channelCountsDiffer() && after.getMapping() == undo);
    }
    CHECK (after.getFollowed() == 0 && after.getMapping() != channelorder::identity());   // the saved copy plays

    Processor loaded;
    configure (loaded, 12);
    loaded.setStateInformation (data.getData(), (int) data.getSize());
    CHECK (loaded.getRole() == Role::After && loaded.getMapping() == after.getMapping());
    CHECK (loaded.getMapping() != channelorder::identity());
}

/** Afters do not follow each other, several Befores need a choice, and a copy of a Before is told apart. */
static void testSeveral()
{
    Processor a, b;
    for (auto* p : { &a, &b })
    {
        configure (*p, 12);
        p->setRole (Role::After);
    }
    CHECK (through (a, b) == straight (12) && a.getFollowed() == 0);

    Processor first, second;
    makeBefore (first);
    CHECK (a.getFollowed() == first.getIdentity());
    juce::MemoryBlock data;
    first.getStateInformation (data);
    configure (second, 12);
    second.setStateInformation (data.getData(), (int) data.getSize());
    CHECK (second.getRole() == Role::Before && second.getIdentity() != first.getIdentity());

    juce::AudioProcessor::TrackProperties track;
    track.name = juce::String ("Atmos");
    first.updateTrackProperties (track);
    second.updateTrackProperties (track);
    const auto befores = a.getBefores();
    CHECK (befores.size() == 2 && befores[0].name == "Atmos 1" && befores[1].name == "Atmos 2");
    CHECK (a.getFollowed() == 0);
    a.setChosenBefore (second.getIdentity());
    CHECK (a.getFollowed() == second.getIdentity());

    first.setRole (Role::Alone);
    CHECK (a.getBefores().size() == 1);
}

/** Under a named layout JUCE moves channels; the plug-in still counts them as the track does. */
static void testTrackChannels()
{
    using Set = juce::AudioChannelSet;
    constexpr auto vst3 = juce::AudioProcessor::wrapperType_VST3;
    constexpr auto au = juce::AudioProcessor::wrapperType_AudioUnit;
    const auto first = [] (const Set& set, juce::AudioProcessor::WrapperType wrapper)
    {
        const auto all = tlos::trackChannels (set, wrapper);
        return std::vector<int> (all.begin(), all.begin() + set.size());
    };
    CHECK ((first (Set::create7point1(), vst3) == std::vector<int> { 0, 1, 2, 3, 6, 7, 4, 5 }));
    CHECK ((first (Set::create7point1point4(), vst3) == std::vector<int> { 0, 1, 2, 3, 6, 7, 8, 9, 10, 11, 4, 5 }));
   #if JUCE_MAC   // Audio Units, and JUCE's table of their layouts, exist only there
    CHECK ((first (Set::create7point1point4(), au) == std::vector<int> { 0, 1, 2, 3, 4, 5, 8, 9, 10, 11, 6, 7 }));
   #endif
    CHECK (first (Set::create7point1(), au) == straight (8));
    CHECK (first (Set::create7point1SDDS(), vst3) == straight (8));
    CHECK (first (Set::discreteChannels (16), vst3) == straight (16));
    CHECK (first (Set::ambisonic (3), vst3) == straight (16));
    CHECK (first (Set::create7point1point4(), juce::AudioProcessor::wrapperType_Standalone) == straight (12));

    // Track channels 5 and 7 swapped, in a VST3 that JUCE hands a 7.1.4 arrangement.
    juce::AudioProcessor::setTypeOfNextNewPlugin (vst3);
    Processor p;
    juce::AudioProcessor::setTypeOfNextNewPlugin (juce::AudioProcessor::wrapperType_Undefined);
    juce::AudioProcessor::BusesLayout layout;
    layout.inputBuses.add (Set::create7point1point4());
    layout.outputBuses.add (Set::create7point1point4());
    CHECK (p.setBusesLayout (layout));
    p.prepareToPlay (48000.0, 512);
    p.setFormat (kCustom);
    p.assignCustom (4, 6);
    const auto out = heard (p);
    // Track channel 5 is the plug-in's channel 11 (Lrs), track channel 7 its channel 5 (Lss).
    CHECK (out[4] == 10 && out[10] == 4 && out[5] == 5 && out[11] == 11);
}

/** @return The state of a processor. @param p  The processor. */
static juce::MemoryBlock stateOf (Processor& p)
{
    juce::MemoryBlock data;
    p.getStateInformation (data);
    return data;
}

/** Restores a state into a processor on a 12-channel track. @param p  The processor. @param data  The state. */
static void load (Processor& p, const juce::MemoryBlock& data)
{
    configure (p, 12);
    p.setStateInformation (data.getData(), (int) data.getSize());
}

/** An After that joined the only Before stays with it when more Befores appear, also after reopening. */
static void testStaysJoined()
{
    Processor before, after, other;
    configure (after, 12);
    after.setRole (Role::After);
    makeBefore (before);
    CHECK (through (before, after) == straight (12));

    configure (other, 12);
    other.setRole (Role::Before);   // a second pair is being set up
    CHECK (after.getFollowed() == before.getIdentity());
    set (before, "from", 2);
    CHECK (through (before, after) == straight (12));

    // Reopening: another track's Before is there first.
    const auto saved = stateOf (after);
    Processor reopened;
    load (reopened, saved);
    const auto undo = after.getMapping();
    CHECK (reopened.getFollowed() == before.getIdentity() && reopened.getMapping() == undo);
}

/** A duplicated pair follows itself, whichever end is loaded first, and leaves the original alone. */
static void testDuplicatedPair (bool afterFirst)
{
    Processor before, after;
    configure (after, 12);
    after.setRole (Role::After);
    makeBefore (before);
    CHECK (through (before, after) == straight (12));
    const auto beforeState = stateOf (before), afterState = stateOf (after);

    Processor before2, after2;
    if (afterFirst)
        load (after2, afterState);
    load (before2, beforeState);
    if (! afterFirst)
        load (after2, afterState);

    CHECK (before2.getIdentity() != before.getIdentity() && after2.getIdentity() != after.getIdentity());
    set (before2, "from", 2);
    CHECK (through (before2, after2) == straight (12));
    CHECK (through (before, after) == straight (12));
    CHECK (after2.getFollowed() == before2.getIdentity() && after.getFollowed() == before.getIdentity());

    after.setStateInformation (afterState.getData(), (int) afterState.getSize());   // a preset reload is no copy
    CHECK (after.getFollowed() == before.getIdentity());
}

/** Pass-through needs the same layout on both sides. */
static void testLayouts()
{
    Processor p;
    juce::AudioProcessor::BusesLayout layout;
    layout.inputBuses.add (juce::AudioChannelSet::create7point1point4());
    layout.outputBuses.add (juce::AudioChannelSet::discreteChannels (12));
    CHECK (! p.checkBusesLayoutSupported (layout));
}

/** The channel numbers agree with JUCE's own for every layout a host can name. */
static void testAgainstJuce()
{
    int wrong = 0;
    for (int n = 1; n <= 64; ++n)
    {
        const auto arrangement = n == 64 ? ~(Steinberg::Vst::SpeakerArrangement) 0 : ((Steinberg::Vst::SpeakerArrangement) 1 << n) - 1;
        const auto layout = juce::getChannelSetForSpeakerArrangement (arrangement);   // the first n speakers, as Reaper hands them
        if (! layout.has_value() || layout->size() != n || layout->isDiscreteLayout())
            continue;
        const juce::ChannelMapping mapping (*layout);
        const auto ours = tlos::trackChannels (*layout, juce::AudioProcessor::wrapperType_VST3);
        for (int track = 0; track < n; ++track)
            if (ours[(size_t) mapping.getJuceChannelForVst3Channel (track)] != track)
            {
                std::printf ("VST3 %d speakers differ at track channel %d\n", n, track + 1);
                ++wrong;
                break;
            }
    }
    CHECK (wrong == 0);

   #if JUCE_MAC
    int wrongTags = 0;
    for (const auto tag : juce::CoreAudioLayouts::getKnownCoreAudioTags())
    {
        const auto set = juce::CoreAudioLayouts::fromCoreAudio (tag);
        if (set.isDiscreteLayout() || set.getAmbisonicOrder() >= 0 || set.size() > 64)
            continue;
        AudioChannelLayout named {};
        named.mChannelLayoutTag = juce::CoreAudioLayouts::toCoreAudio (set);
        const auto host = juce::CoreAudioLayouts::getCoreAudioLayoutChannels (named);
        const auto ours = tlos::trackChannels (set, juce::AudioProcessor::wrapperType_AudioUnit);
        for (int i = 0; i < set.size(); ++i)
            if (const int track = host.indexOf (set.getTypeOfChannel (i)); track >= 0 && ours[(size_t) i] != track)
            {
                ++wrongTags;
                break;
            }
    }
    CHECK (wrongTags == 0);
   #endif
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
    testPair();
    testSeveral();
    testTrackChannels();
    testStaysJoined();
    testDuplicatedPair (false);
    testDuplicatedPair (true);
    testLayouts();
    testAgainstJuce();
    if (failures == 0)
        std::printf ("All tests passed\n");
    return failures == 0 ? 0 : 1;
}
