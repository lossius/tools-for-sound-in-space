// SPDX-FileCopyrightText: 2026 Trond Lossius
// SPDX-License-Identifier: AGPL-3.0-or-later

/** @file Detector.h
    @brief Turns the announced test channel and the levels that arrive into a channel map. */

#pragma once

#include "channelcheck/LinkRegistry.h"
#include "tlos/Limits.h"

#include <array>
#include <atomic>
#include <cstdint>

namespace channelcheck
{

/** The channel map of a returning instance: for every channel sent, the channels it came back on.

    update() is for the audio thread; the getters may be called from any thread. */
class Detector
{
public:
    static constexpr float kFloorDb = -60.0f;        ///< Quieter than this is silence.
    static constexpr float kWindowDb = 30.0f;        ///< Channels this far below the loudest do not count.
    static constexpr double kTailSeconds = 1.2;      ///< How long after a test stops its delayed sound is still counted.

    /** Creates an empty map. */
    Detector() noexcept { clear(); }

    /** Forgets the map. */
    void clear() noexcept;

    /** Takes in one block. @param announcement  What the sender is testing. @param peaks  Peak of each channel in this block.
        @param channels  How many channels `peaks` has. @param samples  Length of the block. @param sampleRate  In Hz. */
    void update (const Announcement& announcement, const float* peaks, int channels, int samples, double sampleRate) noexcept;

    /** @return Whether a channel has been tested since the map was cleared. @param sent  Zero-based. */
    bool isTested (int sent) const noexcept { return tested[(size_t) sent].load(); }

    /** @return Whether the sound of `sent` came back on `returned`. @param sent  Zero-based. @param returned  Zero-based. */
    bool cameBack (int sent, int returned) const noexcept { return level (sent, returned) > kNothing; }

    /** @return The level on `returned` in dB relative to the loudest channel for `sent` (0 or less); only if cameBack().
        @param sent  Zero-based. @param returned  Zero-based. */
    float level (int sent, int returned) const noexcept { return levels[(size_t) sent][(size_t) returned].load(); }

    /** @return Whether sound arrived lately while nothing was being tested, which would spoil a map. */
    bool hearsOtherSound() const noexcept { return otherSound.load(); }

    /** @return A number that changes when the map changes. */
    std::uint32_t revision() const noexcept { return changes.load(); }

private:
    static constexpr float kNothing = -1000.0f;   ///< The stored level of a channel that did not come back.

    /** Writes the row of the channel being listened to from the peaks gathered so far. */
    void finish() noexcept;

    std::array<std::array<std::atomic<float>, tlos::kMaxChannels>, tlos::kMaxChannels> levels;   ///< [sent][returned], dB.
    std::array<std::atomic<bool>, tlos::kMaxChannels> tested;   ///< Which rows are filled.
    std::atomic<bool> otherSound { false };                     ///< See hearsOtherSound().
    std::atomic<std::uint32_t> changes { 0 };                   ///< See revision().

    std::array<float, tlos::kMaxChannels> gathered {};   ///< Highest peak per channel since the burst began (audio thread).
    Announcement listening;                              ///< The burst being listened to (audio thread).
    std::uint32_t pass = 0;                              ///< The pass of the map (audio thread).
    double tail = 0.0;                                   ///< Seconds since the sender fell silent (audio thread).
    double sinceOther = 1.0e9;                           ///< Seconds since other sound was heard (audio thread).
};

} // namespace channelcheck
