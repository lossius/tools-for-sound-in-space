// SPDX-FileCopyrightText: 2026 Trond Lossius
// SPDX-License-Identifier: AGPL-3.0-or-later

/** @file ProcessorTests.cpp
    @brief Offline tests of ChannelCheck's processor: pass-through, mute and solo, tests, and a map between two instances. */

#include "PluginProcessor.h"

#include <cstdio>
#include <deque>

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
constexpr int kBlock = 480;   ///< 10 ms.

/** Sets a parameter to a real value (as a host would). */
void setParam (ChannelCheckAudioProcessor& p, const juce::String& id, float value)
{
    auto* prm = p.getValueTreeState().getParameter (id);
    prm->setValueNotifyingHost (prm->convertTo0to1 (value));
}

/** Gives the processor `n` channels in and out, at 48 kHz. */
void configure (ChannelCheckAudioProcessor& p, int n)
{
    juce::AudioProcessor::BusesLayout layout;
    layout.inputBuses.add (juce::AudioChannelSet::discreteChannels (n));
    layout.outputBuses.add (juce::AudioChannelSet::discreteChannels (n));
    CHECK (p.setBusesLayout (layout));
    p.setPlayConfigDetails (n, n, 48000.0, kBlock);
    p.prepareToPlay (48000.0, kBlock);
}

/** Runs one block of a constant 0.5 on every channel. @return The block. */
juce::AudioBuffer<float> constant (ChannelCheckAudioProcessor& p, int n)
{
    juce::AudioBuffer<float> buffer (n, kBlock);
    juce::MidiBuffer midi;
    for (int ch = 0; ch < n; ++ch)
        juce::FloatVectorOperations::fill (buffer.getWritePointer (ch), 0.5f, kBlock);
    p.processBlock (buffer, midi);
    return buffer;
}
}

/** What the host says the track is, and the order the plug-in then gets its channels in. */
static void testHostLayout()
{
    ChannelCheckAudioProcessor p;
    configure (p, 12);
    CHECK (p.getHostLayoutText() == "Host layout: none (12 channels)");
    CHECK (p.getHostLayoutExplanation().contains ("the track's"));

    juce::AudioProcessor::BusesLayout layout;
    layout.inputBuses.add (juce::AudioChannelSet::create7point1point4());
    layout.outputBuses.add (juce::AudioChannelSet::create7point1point4());
    CHECK (p.setBusesLayout (layout));
    CHECK (p.getHostLayoutText().startsWith ("Host layout: 7.1.4"));
    CHECK (p.getHostLayoutExplanation().contains ("L R C Lfe Lss Rss Tfl Tfr Trl Trr Lrs Rrs"));

    // Reaper gives the first N speakers of VST3's list; at 12 that set has no name.
    using Set = juce::AudioChannelSet;
    const auto unnamed = Set::channelSetWithChannels ({ Set::left, Set::right, Set::centre, Set::LFE, Set::leftSurround, Set::rightSurround,
                                                        Set::leftCentre, Set::rightCentre, Set::centreSurround, Set::leftSurroundSide,
                                                        Set::rightSurroundSide, Set::topMiddle });
    layout.inputBuses.getReference (0) = unnamed;
    layout.outputBuses.getReference (0) = unnamed;
    CHECK (p.setBusesLayout (layout));
    CHECK (p.getHostLayoutText() == "Host layout: unnamed (12 speakers)");
    CHECK (p.getHostLayoutExplanation().contains ("L R C Lfe Ls Rs Lc Rc Cs Lss Rss Tm"));
    CHECK (! p.getHostLayoutExplanation().contains ("Unknown"));
    layout.inputBuses.getReference (0) = Set::create7point1point4();

    layout.outputBuses.getReference (0) = juce::AudioChannelSet::stereo();
    CHECK (p.setBusesLayout (layout));
    CHECK (p.getHostLayoutText().contains ("7.1.4") && p.getHostLayoutText().contains ("out Stereo"));
}

/** Untouched audio, mute and solo, the count, and a test of one channel. */
static void testAlone()
{
    ChannelCheckAudioProcessor p;
    configure (p, 4);
    CHECK (p.getActiveChannels() == 4);
    auto b = constant (p, 4);
    for (int ch = 0; ch < 4; ++ch)
        CHECK (b.getSample (ch, 0) == 0.5f && b.getSample (ch, kBlock - 1) == 0.5f);

    setParam (p, ChannelCheckAudioProcessor::muteId (1), 1.0f);
    constant (p, 4);
    b = constant (p, 4);
    CHECK (b.getSample (1, 10) == 0.0f && b.getSample (0, 10) == 0.5f);
    setParam (p, ChannelCheckAudioProcessor::soloId (2), 1.0f);
    constant (p, 4);
    b = constant (p, 4);
    CHECK (b.getSample (0, 10) == 0.0f && b.getSample (2, 10) == 0.5f);

    // Channels above the count pass through.
    setParam (p, ChannelCheckAudioProcessor::countId(), 3.0f);
    constant (p, 4);
    b = constant (p, 4);
    CHECK (b.getSample (3, 10) == 0.5f && p.getActiveChannels() == 3);

    // A test ignores mute, silences the rest, and stops by itself.
    p.setTestChannel (1);
    float loudest = 0.0f, other = 0.0f;
    for (int i = 0; i < 60; ++i)
    {
        b = constant (p, 4);
        if (i > 3)
        {
            loudest = std::max (loudest, b.getMagnitude (1, 0, kBlock));
            other = std::max (other, b.getMagnitude (0, 0, kBlock));
        }
    }
    CHECK (p.getTestChannel() == 1 && loudest > 0.02f && other == 0.0f);
    for (int i = 0; i < 3100; ++i)
        constant (p, 4);
    CHECK (p.getTestChannel() == -1);
}

/** A Send and a Return with a reordering, delaying "plug-in" between them make the map; a pass can be asked for by either. */
static void testMap()
{
    using Role = ChannelCheckAudioProcessor::Role;
    ChannelCheckAudioProcessor send, back;
    configure (send, 4);
    configure (back, 4);
    juce::AudioProcessor::TrackProperties track;
    track.name = juce::String ("Atmos master");
    send.updateTrackProperties (track);
    send.setRole (Role::Send);
    back.setRole (Role::Return);
    CHECK (back.getLinkedSender() == send.getIdentity());
    CHECK (back.getSenders().size() == 1 && back.getSenders()[0].name == "Atmos master");

    const int to[4] = { 1, 0, 3, 2 };   // where each channel of the plug-in between goes
    std::deque<juce::AudioBuffer<float>> delay;
    for (int i = 0; i < 20; ++i)        // 200 ms
        delay.emplace_back (4, kBlock).clear();

    back.toggleTestAll();   // from the returning end
    juce::MidiBuffer midi;
    bool sawPass = false;
    for (int block = 0; block < 900; ++block)
    {
        juce::AudioBuffer<float> a (4, kBlock), moved (4, kBlock);
        a.clear();
        send.processBlock (a, midi);
        for (int ch = 0; ch < 4; ++ch)
            moved.copyFrom (to[ch], 0, a, ch, 0, kBlock);
        delay.push_back (moved);
        auto out = delay.front();
        delay.pop_front();
        back.processBlock (out, midi);
        sawPass = sawPass || back.isTestingAll();
    }
    CHECK (sawPass && ! back.isTestingAll() && ! send.isTestingAll());
    const auto& map = back.getDetector();
    for (int sent = 0; sent < 4; ++sent)
    {
        CHECK (map.isTested (sent));
        for (int ch = 0; ch < 4; ++ch)
            CHECK (map.cameBack (sent, ch) == (ch == to[sent]));
    }

    // Saved and restored: the role, the sender followed and the identity; a copy of a sender gets its own.
    back.setChosenSender (send.getIdentity());
    juce::MemoryBlock state, sendState;
    back.getStateInformation (state);
    send.getStateInformation (sendState);
    ChannelCheckAudioProcessor back2, copy;
    back2.setStateInformation (state.getData(), (int) state.getSize());
    copy.setStateInformation (sendState.getData(), (int) sendState.getSize());
    CHECK (back2.getRole() == Role::Return && back2.getLinkedSender() == send.getIdentity());
    CHECK (copy.getRole() == Role::Send && copy.getIdentity() != send.getIdentity());
    CHECK (back2.getSenders().size() == 2);

    // Two senders with one name are numbered; the chosen one stays.
    copy.updateTrackProperties (track);
    CHECK (back2.getSenders()[0].name == "Atmos master 1" && back2.getSenders()[1].name == "Atmos master 2");
    CHECK (back2.getLinkedSender() == send.getIdentity());
    send.setRole (Role::Alone);
    CHECK (back2.getLinkedSender() == copy.getIdentity());
}

/** Runs all tests. @return 0 if every check passed, otherwise 1. */
int main()
{
    juce::ScopedJuceInitialiser_GUI juceInit;
    testHostLayout();
    testAlone();
    testMap();

    if (failures == 0)
        std::printf ("All processor tests passed\n");
    return failures == 0 ? 0 : 1;
}
