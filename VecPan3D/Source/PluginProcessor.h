// SPDX-FileCopyrightText: 2026 Trond Lossius
// SPDX-License-Identifier: AGPL-3.0-or-later

/** @file PluginProcessor.h
    @brief VecPan3D's audio processor: speaker hand-over and the 3D VBAP panning itself. */

#pragma once

#include "vecpan3d/Vbap3d.h"
#include "tlos/Exchange.h"
#include "tlos/Hull.h"
#include "tlos/SpatialProcessor.h"

#include <array>
#include <atomic>
#include <cstdint>
#include <vector>

/** VecPan3D's audio processor.

    Pans n source channels (the plugin's inputs) to m speaker channels (its outputs) with three-dimensional vector base
    amplitude panning (see vecpan3d::computeGains). Sources and speakers have a height, kept in the per-channel parameters
    "src<N>z" and "spk<N>z". The rest comes from tlos::SpatialProcessor; the speakers are handed to processBlock() through a
    tlos::Exchange, and gains are ramped linearly across each block. */
class VecPan3DAudioProcessor final : public tlos::SpatialProcessor
{
public:
    /** Creates the processor: any layout up to 64 channels in and out, and all parameters. */
    VecPan3DAudioProcessor();

    /** Resets the gain ramps so that the first block starts at its target gains. */
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;

    /** Nothing to release (nothing is allocated per run). */
    void releaseResources() override;

    /** Pans the input channels to the output channels. Real-time safe: no allocation, locks or I/O. */
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    /** Creates the editor (see VecPan3DAudioProcessorEditor). */
    juce::AudioProcessorEditor* createEditor() override;

    /** @return The plugin's name. */
    const juce::String getName() const override { return JucePlugin_Name; }

    /** Message thread. Publishes the speaker positions to the audio thread if they or their number changed.
        Called by a timer; also call it directly after changing speaker parameters when no message loop is
        running (e.g. in tests). */
    void refreshLayout() override;

    /** @return Polar: the positions of a VBAP layout are angles, so the tables and the pad grid start in azimuth and distance. */
    CoordinateMode defaultCoordinateMode() const override { return CoordinateMode::Polar; }

    /** @return true: sources and speakers have a height. */
    bool usesHeight() const override { return true; }

    /** @return The height column, "z". */
    std::vector<tlos::SpeakerColumn> getSourceColumns() const override;
    /** @copydoc getSourceColumns() */
    std::vector<tlos::SpeakerColumn> getSpeakerColumns() const override;

    /** @return The plug-in's own layouts (3D) followed by the family's flat ones. */
    juce::StringArray getOutputSetupTexts() const override;
    /** @return The layout a new instance with `channels` outputs starts with, or empty for a ring. */
    juce::String getDefaultOutputSetup (int channels) const override;

    /** Message thread. Moves every speaker that takes part (in use and not excluded) to the reference sphere: the distance of the farthest
        one (see vecpan3d::Layout::referenceRadius(), limited to the coordinate range), keeping its direction. A speaker at the listener has
        no direction and stays. One undo step; works whatever the Edit/View menus say, like the tables.
        @return Whether any speaker moved. */
    bool placeSpeakersOnSphere();

    /** @return "Place speakers on sphere" (see placeSpeakersOnSphere()), for the speakers table window. */
    std::optional<tlos::SpeakerAction> getSpeakerAction() override;

    /** @return /vbap/centre: the centre radius. */
    std::vector<tlos::OscParameter> getOscParameters() const override;

    /** @return The current settings of the panning law (the outside rolloff and the centre radius). Safe to call from any thread. */
    vecpan3d::VbapSettings getSettings() const noexcept;

protected:
    /** Starts the next block from the restored positions without a ramp, and republishes the speakers. */
    void stateRestored() override;

private:
    /** The speakers in use at one moment, handed to the audio thread. Never changed after publishing. */
    struct SpeakerSet
    {
        vecpan3d::Layout layout;           ///< The triangulation of the speakers' directions.
        std::vector<int> channelOf;        ///< Output channel of each speaker (they differ from the channel numbers when speakers are excluded).
        std::uint64_t id = 0;              ///< Distinguishes this set from all earlier ones (see GainKey).
    };

    /** One row of gains per source, one entry per speaker. */
    using GainMatrix = std::array<std::array<float, tlos::kMaxChannels>, tlos::kMaxChannels>;

    // Message thread -> audio thread
    tlos::Exchange<SpeakerSet> exchange;       ///< Hands speaker sets to the audio thread.
    std::vector<vecpan3d::Vec3> publishedPositions;  ///< Speakers of the last published set (message thread only).
    std::vector<int> publishedChannels;              ///< Their channels.
    bool havePublished = false;                ///< Whether anything has been published (message thread only).
    std::uint64_t nextSetId = 1;               ///< Id of the next published set (message thread only).

    std::atomic<float>* centreRadiusParam = nullptr;   ///< Raw value of "Centre Radius".
    std::array<std::atomic<float>*, tlos::kMaxChannels> heightOfSource {};  ///< Raw values of the source heights.

    // Audio thread only
    GainMatrix prevGains {};   ///< Gains at the end of the previous block (with trim, mute and solo).
    GainMatrix panGains {};    ///< The panning gains of each source alone: what the cache holds.
    GainMatrix targetGains {}; ///< Gains wanted at the end of this block (with trim, mute and solo).
    int prevUsedSpeakers = 0;  ///< Speakers in use in the previous block.

    /** What prevGains[s] was computed from, so unchanged sources need no new computation. */
    struct GainKey
    {
        float x = 0.0f;              ///< Source x position.
        float y = 0.0f;              ///< Source y position.
        float z = 0.0f;              ///< Source height.
        float spread = 0.0f;         ///< Source spread radius.
        float outside = 0.0f;        ///< Outside rolloff the gains were computed with.
        float centre = 0.0f;         ///< Centre radius the gains were computed with.
        std::uint64_t setId = 0;     ///< SpeakerSet::id the gains belong to.
        bool valid = false;          ///< False until gains have been computed.
    };
    std::array<GainKey, tlos::kMaxChannels> gainKeys {}; ///< Per source: what prevGains was computed from.
    std::atomic<bool> restartRamp { true }; ///< Set from any thread: the next block starts at its target gains.
    juce::AudioBuffer<float> inputCopy;     ///< Copy of the inputs, so that outputs may overwrite the buffer.

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VecPan3DAudioProcessor)
};
