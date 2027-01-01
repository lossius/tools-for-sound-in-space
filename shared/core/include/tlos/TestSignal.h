// SPDX-FileCopyrightText: 2026 Trond Lossius
// SPDX-License-Identifier: AGPL-3.0-or-later

/** @file TestSignal.h
    @brief The noise bursts that check an output channel or the panning of a source. */

#pragma once

#include <cstdint>

namespace tlos
{

/** Where the test signal goes. */
struct TestTarget
{
    /** What kind of channel. */
    enum class Kind
    {
        None,     ///< Silent: no test.
        Source,   ///< The input of a source; it is panned like any audio.
        Speaker   ///< An output channel, directly.
    };

    Kind kind = Kind::None;   ///< The kind of channel.
    int index = 0;            ///< Zero-based channel.

    /** @return Whether both are the same channel. */
    friend bool operator== (const TestTarget&, const TestTarget&) = default;
};

/** Pink noise in short bursts, on one channel at a time.

    A plain value without allocation: a copy produces the same samples, so two places in a block can read the same
    stretch of signal. Used by one thread at a time. */
class TestSignal
{
public:
    static constexpr double kLevelDb = -24.0;       ///< RMS level of a burst in dBFS.
    static constexpr double kBurstSeconds = 0.7;    ///< Length of a burst.
    static constexpr double kGapSeconds = 0.3;      ///< Silence between bursts.
    static constexpr double kRampSeconds = 0.01;    ///< Fade at the ends of a burst and when the test starts or stops.

    static constexpr int kSingleBursts = 3;         ///< Bursts of a plug-in's test of one channel.

    /** One sample of the test. */
    struct Sample
    {
        float noise = 0.0f;       ///< The test signal, to add to the channel of `target`.
        float programme = 1.0f;   ///< Gain for all other audio on the side (inputs or outputs) of `target`.
        TestTarget target;        ///< The channel; while a test fades out, still the old one.
    };

    /** Sets the sample rate. @param newRate  In Hz. */
    void setSampleRate (double newRate) noexcept;

    /** Tests one channel; a target of kind None stops.
        @param target      The channel.
        @param burstLimit  The test stops by itself after this many bursts (0 = it goes on until told otherwise). */
    void play (TestTarget target, int burstLimit = 0) noexcept;

    /** Tests the channels 0 .. `count` - 1 of a kind with one burst each, then stops. @param kind  Sources or speakers. @param count  How many. */
    void playAll (TestTarget::Kind kind, int count) noexcept;

    /** Sets the silence between bursts (kGapSeconds unless set). @param seconds  The gap. */
    void setGap (double seconds) noexcept { gapSeconds = seconds; }

    /** @return How many bursts have started since this object was made; it tells one burst from the next. */
    std::uint32_t burstCount() const noexcept { return bursts; }

    /** @return The channel being tested (kind None when stopped or fading out). */
    TestTarget current() const noexcept { return wanted; }

    /** @return Whether a pass through all channels is running. */
    bool isSequence() const noexcept { return sequenceCount > 0; }

    /** @return Whether the next samples are anything but silent noise and an untouched programme. */
    bool isActive() const noexcept { return wanted.kind != TestTarget::Kind::None || level > 0.0f || programme < 1.0f; }

    /** @return The next sample. */
    Sample next() noexcept;

private:
    /** @return The next value of the pink noise, before the level. */
    float pink() noexcept;

    double rate = 48000.0;          ///< Sample rate in Hz.
    double gapSeconds = kGapSeconds;   ///< Silence between bursts.
    std::uint32_t bursts = 0;       ///< Bursts started.
    TestTarget wanted;              ///< The channel asked for.
    TestTarget sounding;            ///< The channel the noise is on.
    int sequenceCount = 0;          ///< Channels of the pass through all (0 = a single channel).
    int burstsLeft = 0;             ///< Bursts still to finish of a limited test (0 = no limit).
    std::int64_t position = 0;      ///< Samples since the burst period began.
    float level = 0.0f;             ///< Fade of the noise, 0..1.
    float programme = 1.0f;         ///< Fade of the other audio, 1 = untouched.
    std::uint32_t seed = 0x2463534u;   ///< State of the noise generator.
    float b0 = 0.0f;                ///< Slow state of the pink filter.
    float b1 = 0.0f;                ///< Middle state of the pink filter.
    float b2 = 0.0f;                ///< Fast state of the pink filter.
};

} // namespace tlos
