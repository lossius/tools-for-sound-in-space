// SPDX-FileCopyrightText: 2026 Trond Lossius
// SPDX-License-Identifier: AGPL-3.0-or-later

/** @file PluginProcessor.cpp
    @brief Speaker publishing and the real-time 3D VBAP panning loop. */

#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "VecPan3DParameters.h"
#include "VecPan3DSetups.h"
#include "tlos/Parameters.h"

#include <algorithm>
#include <cmath>

VecPan3DAudioProcessor::VecPan3DAudioProcessor()
    : SpatialProcessor (BusesProperties()
                            .withInput  ("Sources",  juce::AudioChannelSet::stereo(), true)
                            .withOutput ("Speakers", juce::AudioChannelSet::stereo(), true),
                        "VecPan3D", vecpan3d::params::createParameters())
{
    centreRadiusParam = apvts.getRawParameterValue (vecpan3d::params::kCentreRadiusId);
    for (int i = 0; i < tlos::kMaxChannels; ++i)
        heightOfSource[(size_t) i] = apvts.getRawParameterValue (tlos::params::sourceId (i, 'z'));
}

namespace
{
/** The height column of a kind (see tlos::SpatialProcessor::usesHeight()). */
tlos::SpeakerColumn heightColumn (std::function<juce::String (int)> idFor)
{
    tlos::SpeakerColumn column;
    column.title = "Z (m)";
    column.attribute = "z";
    column.idFor = std::move (idFor);
    column.minimum = -tlos::params::kCoordRange;
    column.maximum = tlos::params::kCoordRange;
    column.defaultValue = 0.0;
    column.help = "Height in metres above the listener's ears; negative is below.";
    return column;
}
}

std::vector<tlos::SpeakerColumn> VecPan3DAudioProcessor::getSourceColumns() const
{
    return { heightColumn ([] (int i) { return tlos::params::sourceId (i, 'z'); }) };
}

std::vector<tlos::SpeakerColumn> VecPan3DAudioProcessor::getSpeakerColumns() const
{
    return { heightColumn ([] (int i) { return tlos::params::speakerId (i, 'z'); }) };
}

juce::StringArray VecPan3DAudioProcessor::getOutputSetupTexts() const
{
    juce::StringArray texts;
    for (int i = 0; i < vecpan3d_setups::namedResourceListSize; ++i)
    {
        int size = 0;
        if (const char* data = vecpan3d_setups::getNamedResource (vecpan3d_setups::namedResourceList[i], size))
            texts.add (juce::String::fromUTF8 (data, size));
    }
    // The flat "beds" of the family leave the height channels out; the layouts above have them in their places.
    for (const auto& text : SpatialProcessor::getOutputSetupTexts())
        if (! text.contains (".4 bed"))
            texts.add (text);
    return texts;
}

juce::String VecPan3DAudioProcessor::getDefaultOutputSetup (int channels) const
{
    switch (channels)
    {
        case 2:  return "Stereo";
        case 4:  return "Quad";
        case 6:  return "5.1 (SMPTE order)";
        case 8:  return "Cube";
        case 10: return "Atmos 5.1.4";
        case 12: return "Atmos 7.1.4";
        case 16: return "Atmos 9.1.6";
        case 24: return "Dome 24";
        case 60: return "60 channels symmetric";
        default: return {};
    }
}

std::vector<tlos::OscParameter> VecPan3DAudioProcessor::getOscParameters() const
{
    return { { "/vbap/centre", vecpan3d::params::kCentreRadiusId } };
}

vecpan3d::VbapSettings VecPan3DAudioProcessor::getSettings() const noexcept
{
    return { getOutsideRolloff(), (double) centreRadiusParam->load() };
}

std::optional<tlos::SpeakerAction> VecPan3DAudioProcessor::getSpeakerAction()
{
    return tlos::SpeakerAction { "Place speakers on sphere",
                                 "VBAP uses only the direction of a speaker. This moves every speaker that takes part to the reference sphere (the distance "
                                 "of the farthest one), keeping its direction, so that all speakers are at the same distance. "
                                 "One undo step. Beyond that sphere the level of a source falls off (Outside rolloff).",
                                 [this] { placeSpeakersOnSphere(); } };
}

bool VecPan3DAudioProcessor::placeSpeakersOnSphere()
{
    const auto speakers = getIncludedSpeakers();
    std::vector<tlos::Point3> at;
    double radius = 0.0;

    for (size_t i = 0; i < speakers.positions.size(); ++i)
    {
        at.push_back ({ speakers.positions[i].x, speakers.positions[i].y, getHeight (true, speakers.channelOf[i]) });
        radius = std::max (radius, std::hypot (at.back().x, at.back().y, at.back().z));
    }

    radius = std::min (radius, (double) tlos::params::kCoordRange);
    if (radius < 1e-9)
        return false;

    std::vector<int> channels;
    std::vector<tlos::Point3> moved;
    for (size_t i = 0; i < at.size(); ++i)
    {
        const double d = std::hypot (at[i].x, at[i].y, at[i].z);
        if (d < 1e-9 || std::abs (d - radius) < 1e-4)
            continue;

        channels.push_back (speakers.channelOf[i]);
        moved.push_back ({ at[i].x * radius / d, at[i].y * radius / d, at[i].z * radius / d });
    }

    if (channels.empty())
        return false;

    setSpeakerPositions3 (channels, moved);
    return true;
}

void VecPan3DAudioProcessor::refreshLayout()
{
    const auto speakers = getIncludedSpeakers();
    std::vector<vecpan3d::Vec3> positions;
    for (size_t i = 0; i < speakers.positions.size(); ++i)
        positions.push_back ({ speakers.positions[i].x, speakers.positions[i].y, getHeight (true, speakers.channelOf[i]) });

    const auto same = [] (const vecpan3d::Vec3& a, const vecpan3d::Vec3& b)
    {
        return juce::exactlyEqual (a.x, b.x) && juce::exactlyEqual (a.y, b.y) && juce::exactlyEqual (a.z, b.z);
    };

    if (havePublished && speakers.channelOf == publishedChannels && positions.size() == publishedPositions.size()
        && std::equal (positions.begin(), positions.end(), publishedPositions.begin(), same))
        return;

    auto set = std::make_unique<SpeakerSet>();
    set->layout = vecpan3d::Layout (positions);
    set->channelOf = speakers.channelOf;
    set->id = nextSetId++;
    exchange.publish (std::move (set));

    publishedPositions = positions;
    publishedChannels = speakers.channelOf;
    havePublished = true;
}

void VecPan3DAudioProcessor::stateRestored()
{
    restartRamp = true; // start from the restored positions without a ramp
    refreshLayout();
}

void VecPan3DAudioProcessor::prepareToPlay (double, int samplesPerBlock)
{
    const int n = std::min (getTotalNumInputChannels(), tlos::kMaxChannels);
    inputCopy.setSize (std::max (n, 1), std::max (samplesPerBlock, 1), false, false, true);
    restartRamp = true;

    // First run only: give the active channels a sensible default layout.
    initialiseLayoutIfFirstRun();
}

void VecPan3DAudioProcessor::releaseResources()
{
    exchange.release();
}

void VecPan3DAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int n = std::min (getTotalNumInputChannels(),  tlos::kMaxChannels);
    const int m = std::min (getTotalNumOutputChannels(), tlos::kMaxChannels);
    const int numSamples = buffer.getNumSamples();
    const int chunkMax = inputCopy.getNumSamples();

    if (numSamples == 0)
        return;

    if (inputCopy.getNumChannels() < n || buffer.getNumChannels() < std::max (n, m))
    {
        buffer.clear();
        return;
    }

    inputsToTrackOrder (buffer);
    beginTestSignal (buffer, n);
    recordInputLevels (buffer, n);

    // Target gains from the current source positions, the settings and the latest published speakers.
    const SpeakerSet* speakers = exchange.acquire();
    const float outside = outsideRolloffParam->load(), centre = centreRadiusParam->load();

    // Sources beyond the "Number of Sources" setting get no gains, so they fade out and stay silent.
    // (The speaker set only contains the speakers in use, so unused outputs stay silent too.)
    const int usedSources = getActiveSources();
    const int usedSpeakers = getActiveSpeakers();
    const int activeSources = std::min (n, usedSources);

    for (int s = 0; s < n; ++s)
    {
        auto& key = gainKeys[(size_t) s];
        auto& row = panGains[(size_t) s];

        if (s >= activeSources || speakers == nullptr)
        {
            key.valid = false;
            row.fill (0.0f);
            continue;
        }

        // A source that has not moved, with unchanged speakers and settings, keeps its panning gains.
        const float x = srcX[(size_t) s]->load(), y = srcY[(size_t) s]->load(), z = heightOfSource[(size_t) s]->load(), spread = srcSpread[(size_t) s]->load();
        if (key.valid && key.setId == speakers->id && juce::exactlyEqual (key.x, x) && juce::exactlyEqual (key.y, y) && juce::exactlyEqual (key.z, z)
            && juce::exactlyEqual (key.spread, spread) && juce::exactlyEqual (key.outside, outside)
            && juce::exactlyEqual (key.centre, centre))
            continue;

        const auto gains = vecpan3d::computeGains (speakers->layout, { (double) x, (double) y, (double) z }, (double) spread, { (double) outside, (double) centre });
        row.fill (0.0f);
        for (int i = 0; i < gains.count; ++i)
            row[(size_t) speakers->channelOf[(size_t) gains.speaker[(size_t) i]]] = gains.gain[(size_t) i];

        key = { x, y, z, spread, outside, centre, speakers->id, true };
    }

    // Trim, mute and solo of the sources and speakers scale the panning gains.
    tlos::ChannelGains channelGains;
    getChannelGains (channelGains);

    for (int s = 0; s < n; ++s)
        for (int k = 0; k < tlos::kMaxChannels; ++k)
            targetGains[(size_t) s][(size_t) k] = panGains[(size_t) s][(size_t) k] * channelGains.sources[(size_t) s] * channelGains.speakers[(size_t) k];

    if (restartRamp.exchange (false))
    {
        prevGains = targetGains;
        prevUsedSpeakers = usedSpeakers;
    }

    // Gains ramp linearly from the previous block's values to the new ones across the whole block.
    // Blocks larger than the prepared size are processed in chunks, keeping the ramp continuous.
    for (int start = 0; start < numSamples; start += chunkMax)
    {
        const int len = std::min (chunkMax, numSamples - start);

        for (int ch = 0; ch < n; ++ch)
            inputCopy.copyFrom (ch, 0, buffer, ch, start, len);

        for (int ch = 0; ch < m; ++ch)
            buffer.clear (ch, start, len);

        const float f0 = (float) start / (float) numSamples;
        const float f1 = (float) (start + len) / (float) numSamples;
        const int speakerLimit = std::max (std::min (m, tlos::kMaxChannels), 0);

        for (int s = 0; s < n; ++s)
        {
            const float* in = inputCopy.getReadPointer (s);
            const auto& prev = prevGains[(size_t) s];
            const auto& next = targetGains[(size_t) s];

            // The previous gains may belong to a larger speaker set, so go through every output.
            for (int k = 0; k < speakerLimit; ++k)
            {
                const float g0 = prev[(size_t) k], g1 = next[(size_t) k];
                if (g0 == 0.0f && g1 == 0.0f)
                    continue;

                float* out = buffer.getWritePointer (k) + start;
                float a = g0 + (g1 - g0) * f0;
                const float inc = ((g0 + (g1 - g0) * f1) - a) / (float) len;

                // A constant gain (the common case) uses the SIMD multiply-add; a ramp computes a + inc * i,
                // which has no sample-to-sample dependency, so the compiler can vectorise it.
                if (juce::exactlyEqual (g0, g1))
                {
                    juce::FloatVectorOperations::addWithMultiply (out, in, a, len);
                }
                else
                {
                    for (int i = 0; i < len; ++i)
                        out[i] += in[i] * (a + inc * (float) i);
                }
            }
        }
    }

    // Unused speakers are always silent, even while an older speaker set that still contains them is in
    // use (the new one is published within ~33 ms). Outputs that were in use during the previous block
    // fade out over this block; all others are cleared.
    for (int ch = usedSpeakers; ch < m; ++ch)
    {
        if (ch < prevUsedSpeakers)
        {
            float* data = buffer.getWritePointer (ch);
            const float step = 1.0f / (float) numSamples;
            float g = 1.0f;
            for (int i = 0; i < numSamples; ++i)
            {
                data[i] *= g;
                g -= step;
            }
        }
        else
        {
            buffer.clear (ch, 0, numSamples);
        }
    }
    prevUsedSpeakers = usedSpeakers;

    for (int s = 0; s < n; ++s)
        prevGains[(size_t) s] = targetGains[(size_t) s];

    endTestSignal (buffer, m);
    recordOutputLevels (buffer, m);
    outputsToHostOrder (buffer);
}

juce::AudioProcessorEditor* VecPan3DAudioProcessor::createEditor()
{
    return new VecPan3DAudioProcessorEditor (*this);
}

/** Entry point used by the JUCE plugin wrappers (VST3, AU, Standalone) to create the processor. */
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new VecPan3DAudioProcessor();
}
