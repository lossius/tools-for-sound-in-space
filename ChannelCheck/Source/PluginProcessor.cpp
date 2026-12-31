// SPDX-FileCopyrightText: 2026 Trond Lossius
// SPDX-License-Identifier: AGPL-3.0-or-later

/** @file PluginProcessor.cpp
    @brief ChannelCheck's processor. */

#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
using Kind = tlos::TestTarget::Kind;   ///< The generator's channel kinds.

constexpr std::uint32_t kPassBit = 1u << 8;   ///< In a request or in `playing`: all channels.
constexpr const char* kStateTag = "ChannelCheck";   ///< Tag of the saved state; keep it.

/** @return A new identity, never 0. */
std::uint64_t newIdentity()
{
    // 63 bits, so that it survives being written as text.
    return ((std::uint64_t) juce::Random::getSystemRandom().nextInt64() & 0x7fffffffffffffffu) | 1u;
}
}

ChannelCheckAudioProcessor::ChannelCheckAudioProcessor()
    : juce::AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                             .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, kStateTag, createLayout()),
      identity (newIdentity())
{
    countValue = apvts.getRawParameterValue (countId());
    for (int i = 0; i < tlos::kMaxChannels; ++i)
    {
        muteValues[(size_t) i] = apvts.getRawParameterValue (muteId (i));
        soloValues[(size_t) i] = apvts.getRawParameterValue (soloId (i));
    }
    gains.fill (1.0f);
}

ChannelCheckAudioProcessor::~ChannelCheckAudioProcessor()
{
    channelcheck::LinkRegistry::shared().release (slot.exchange (-1));
}

juce::AudioProcessorValueTreeState::ParameterLayout ChannelCheckAudioProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add (std::make_unique<juce::AudioParameterInt> (juce::ParameterID { countId(), 1 }, "Number of Channels", 1, tlos::kMaxChannels, tlos::kMaxChannels));
    for (int i = 0; i < tlos::kMaxChannels; ++i)
    {
        const auto name = "Channel " + juce::String (i + 1);
        layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { muteId (i), 1 }, name + " Mute", false));
        layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { soloId (i), 1 }, name + " Solo", false));
    }
    return layout;
}

bool ChannelCheckAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const int in = layouts.getMainInputChannelSet().size(), out = layouts.getMainOutputChannelSet().size();
    return in > 0 && in <= tlos::kMaxChannels && out > 0 && out <= tlos::kMaxChannels;
}

void ChannelCheckAudioProcessor::prepareToPlay (double sampleRate, int blockSize)
{
    testSignal.setSampleRate (sampleRate);
    testSignal.setGap (kGapSeconds);
    juce::ignoreUnused (blockSize);
}

int ChannelCheckAudioProcessor::getActiveChannels() const noexcept
{
    const int track = std::max (getTotalNumInputChannels(), getTotalNumOutputChannels());
    return juce::jlimit (1, std::max (1, std::min (track, tlos::kMaxChannels)), juce::roundToInt (countValue->load()));
}

juce::String ChannelCheckAudioProcessor::getHostLayoutText() const
{
    const auto in = getChannelLayoutOfBus (true, 0), out = getChannelLayoutOfBus (false, 0);
    const auto name = [] (const juce::AudioChannelSet& set)
    {
        if (set.isDiscreteLayout())
            return "none (" + juce::String (set.size()) + " channels)";
        const auto description = set.getDescription();   // "Unknown" for speakers that make up no format JUCE knows
        return description == "Unknown" ? "unnamed (" + juce::String (set.size()) + " speakers)" : description;
    };
    return "Host layout: " + (in == out ? name (in) : "in " + name (in) + ", out " + name (out));
}

juce::String ChannelCheckAudioProcessor::getHostLayoutExplanation() const
{
    const auto set = getChannelLayoutOfBus (true, 0);
    if (set.isDiscreteLayout())
        return "The host names no speakers, so the channel numbers here are the track's.";

    juce::StringArray order;
    for (const auto type : set.getChannelTypes())
        order.add (juce::AudioChannelSet::getAbbreviatedChannelTypeName (type));
    const auto described = set.getDescription() == "Unknown" ? "The host names " + juce::String (set.size()) + " speakers that make up no known format"
                                                             : "The host says the track is " + set.getDescription();
    return described + ". The plug-in then gets its channels as " + order.joinIntoString (" ")
         + ", which can differ from the track's order, so the numbers here may not be the track's.";
}

void ChannelCheckAudioProcessor::setRole (Role newRole)
{
    if (newRole != getRole())
    {
        setTestChannel (-1);
        role.store ((int) newRole);
        apvts.state.setProperty ("role", (int) newRole, nullptr);
        detector->clear();
        updateSlot();
    }
}

void ChannelCheckAudioProcessor::updateSlot()
{
    auto& registry = channelcheck::LinkRegistry::shared();
    if (getRole() != Role::Send)
    {
        registry.release (slot.exchange (-1));
        return;
    }

    if (slot.load() < 0)
    {
        int claimed = registry.claim (identity);
        if (claimed < 0)   // a duplicated track brings the identity of the original
        {
            identity = newIdentity();
            claimed = registry.claim (identity);
        }
        registry.setName (claimed, trackName.toStdString());
        passSeen.store (registry.passRequests (claimed));   // requests from before this claim are not ours
        slot.store (claimed);
    }
}

void ChannelCheckAudioProcessor::updateTrackProperties (const TrackProperties& properties)
{
    trackName = properties.name.value_or (juce::String());
    channelcheck::LinkRegistry::shared().setName (slot.load(), trackName.toStdString());
}

std::vector<ChannelCheckAudioProcessor::SenderChoice> ChannelCheckAudioProcessor::getSenders() const
{
    const auto senders = channelcheck::LinkRegistry::shared().senders();
    std::vector<SenderChoice> choices;
    for (size_t i = 0; i < senders.size(); ++i)
    {
        auto name = juce::String::fromUTF8 (senders[i].name.c_str());
        if (name.isEmpty())
            name = "Send";

        int same = 0, before = 0;
        for (size_t k = 0; k < senders.size(); ++k)
            if (senders[k].name == senders[i].name)
            {
                ++same;
                before += k < i ? 1 : 0;
            }
        if (same > 1)
            name << " " << (before + 1);
        choices.push_back ({ senders[i].id, name });
    }
    return choices;
}

std::uint64_t ChannelCheckAudioProcessor::getLinkedSender() const noexcept
{
    const auto& registry = channelcheck::LinkRegistry::shared();
    const auto id = chosen.load();
    return registry.find (id) >= 0 ? id : registry.onlySender();
}

void ChannelCheckAudioProcessor::setChosenSender (std::uint64_t id)
{
    chosen.store (id);
    apvts.state.setProperty ("sender", juce::String (id), nullptr);
}

void ChannelCheckAudioProcessor::setTestChannel (int channel) noexcept
{
    const std::uint32_t serial = (request.load() >> 16) + 1;
    request.store ((serial << 16) | (std::uint32_t) (channel + 1));
}

void ChannelCheckAudioProcessor::toggleTestAll() noexcept
{
    if (getRole() == Role::Return)
    {
        channelcheck::LinkRegistry::shared().requestPass (getLinkedSender());
        return;
    }
    const std::uint32_t serial = (request.load() >> 16) + 1;
    request.store ((serial << 16) | kPassBit);
}

int ChannelCheckAudioProcessor::getTestChannel() const noexcept
{
    return (int) (playing.load() & 0xffu) - 1;
}

bool ChannelCheckAudioProcessor::isTestingAll() const noexcept
{
    if (getRole() == Role::Return)
    {
        const auto& registry = channelcheck::LinkRegistry::shared();
        const auto announcement = registry.read (registry.find (getLinkedSender()));
        return announcement.all;
    }
    return (playing.load() & kPassBit) != 0;
}

void ChannelCheckAudioProcessor::togglePass() noexcept
{
    if (testSignal.isSequence())
    {
        testSignal.play ({});
        return;
    }
    testSignal.playAll (Kind::Speaker, getActiveChannels());
    ++pass;
}

void ChannelCheckAudioProcessor::takeRequests() noexcept
{
    if (const auto wanted = request.load(); wanted != requestSeen)
    {
        requestSeen = wanted;
        singleSamples = 0;
        if ((wanted & kPassBit) != 0)
            togglePass();
        else
        {
            const int channel = (int) (wanted & 0xffu) - 1;
            testSignal.play (channel >= 0 && channel < getActiveChannels() ? tlos::TestTarget { Kind::Speaker, channel } : tlos::TestTarget {});
        }
    }

    const int mine = slot.load();
    const auto asked = channelcheck::LinkRegistry::shared().passRequests (mine);
    if (mine >= 0 && asked != passSeen.exchange (asked))
        togglePass();

    if (testSignal.current().kind != Kind::None && testSignal.current().index >= getActiveChannels())
        testSignal.play ({});
}

void ChannelCheckAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    const int samples = buffer.getNumSamples();
    const int in = std::min ({ getTotalNumInputChannels(), buffer.getNumChannels(), tlos::kMaxChannels });
    const int out = std::min ({ getTotalNumOutputChannels(), buffer.getNumChannels(), tlos::kMaxChannels });
    if (samples == 0)
        return;

    for (int ch = in; ch < out; ++ch)
        buffer.clear (ch, 0, samples);

    takeRequests();

    // A returning instance looks at what arrives, before anything is done to it.
    if (getRole() == Role::Return)
    {
        std::array<float, tlos::kMaxChannels> arrived {};
        for (int ch = 0; ch < in; ++ch)
            arrived[(size_t) ch] = buffer.getMagnitude (ch, 0, samples);
        const auto& registry = channelcheck::LinkRegistry::shared();
        const auto id = registry.find (chosen.load()) >= 0 ? chosen.load() : registry.onlySender();
        detector->update (registry.read (registry.find (id)), arrived.data(), in, samples, getSampleRate());
    }

    // Mute and solo, ramped over the block.
    const int count = getActiveChannels();
    bool soloed = false;
    for (int ch = 0; ch < count; ++ch)
        soloed = soloed || soloValues[(size_t) ch]->load() >= 0.5f;

    for (int ch = 0; ch < out; ++ch)
    {
        const bool used = ch < count;
        const float target = ! used ? 1.0f
                           : muteValues[(size_t) ch]->load() >= 0.5f || (soloed && soloValues[(size_t) ch]->load() < 0.5f) ? 0.0f : 1.0f;
        if (gains[(size_t) ch] != 1.0f || target != 1.0f)
            buffer.applyGainRamp (ch, 0, samples, gains[(size_t) ch], target);
        gains[(size_t) ch] = target;
    }

    // The test signal replaces its channel and fades the others out, whatever mute and solo say.
    if (testSignal.isActive())
    {
        for (int i = 0; i < samples; ++i)
        {
            const auto sample = testSignal.next();
            for (int ch = 0; ch < out; ++ch)
            {
                auto* data = buffer.getWritePointer (ch);
                data[i] = data[i] * sample.programme + (sample.target.kind == Kind::Speaker && ch == sample.target.index ? sample.noise : 0.0f);
            }
        }
        if (! testSignal.isSequence() && testSignal.current().kind != Kind::None)
        {
            singleSamples += samples;
            if ((double) singleSamples > kSingleTestSeconds * getSampleRate())
                testSignal.play ({});
        }
    }

    for (int ch = 0; ch < out; ++ch)
    {
        const float peak = buffer.getMagnitude (ch, 0, samples);
        if (peak > peaks[(size_t) ch].load())
            peaks[(size_t) ch].store (peak);
    }

    const auto current = testSignal.current();
    const int channel = current.kind == Kind::None ? -1 : current.index;
    playing.store ((std::uint32_t) (channel + 1) | (testSignal.isSequence() ? kPassBit : 0u));
    channelcheck::LinkRegistry::shared().publish (slot.load(), { channel, testSignal.burstCount(), pass, testSignal.isSequence() });
}

void ChannelCheckAudioProcessor::processBlockBypassed (juce::AudioBuffer<float>&, juce::MidiBuffer&)
{
    // Bypassed it does nothing; a test ends.
    requestSeen = request.load();
    testSignal.play ({});
    playing.store (0);
    channelcheck::LinkRegistry::shared().publish (slot.load(), {});
}

juce::AudioProcessorEditor* ChannelCheckAudioProcessor::createEditor()
{
    return new ChannelCheckAudioProcessorEditor (*this);
}

void ChannelCheckAudioProcessor::getStateInformation (juce::MemoryBlock& destination)
{
    auto state = apvts.copyState();
    state.setProperty ("identity", juce::String (identity), nullptr);
    if (const auto xml = state.createXml())
        copyXmlToBinary (*xml, destination);
}

void ChannelCheckAudioProcessor::setStateInformation (const void* data, int size)
{
    const auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr || ! xml->hasTagName (kStateTag))
        return;

    apvts.replaceState (juce::ValueTree::fromXml (*xml));
    channelcheck::LinkRegistry::shared().release (slot.exchange (-1));
    if (const auto saved = (std::uint64_t) apvts.state.getProperty ("identity").toString().getLargeIntValue(); saved != 0)
        identity = saved;
    chosen.store ((std::uint64_t) apvts.state.getProperty ("sender").toString().getLargeIntValue());
    role.store (juce::jlimit (0, 2, (int) apvts.state.getProperty ("role", 0)));
    updateSlot();
}

/** @return A new processor (the plug-in's entry point). */
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ChannelCheckAudioProcessor();
}
