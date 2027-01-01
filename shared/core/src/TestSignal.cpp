// SPDX-FileCopyrightText: 2026 Trond Lossius
// SPDX-License-Identifier: AGPL-3.0-or-later

/** @file TestSignal.cpp
    @brief The noise bursts that check an output channel or the panning of a source. */

#include "tlos/TestSignal.h"

#include <algorithm>
#include <cmath>

namespace tlos
{

namespace
{
/** RMS of the unscaled pink noise, so that kLevelDb can be given in dBFS. */
constexpr double kPinkRms = 1.7166;
}

void TestSignal::setSampleRate (double newRate) noexcept
{
    if (newRate > 0.0)
        rate = newRate;
}

void TestSignal::play (TestTarget target, int burstLimit) noexcept
{
    wanted = target;
    sequenceCount = 0;
    burstsLeft = std::max (burstLimit, 0);
}

void TestSignal::playAll (TestTarget::Kind kind, int count) noexcept
{
    play (count > 0 ? TestTarget { kind, 0 } : TestTarget {});
    sequenceCount = std::max (count, 0);
}

float TestSignal::pink() noexcept
{
    seed ^= seed << 13;
    seed ^= seed >> 17;
    seed ^= seed << 5;
    const float white = (float) seed * (2.0f / 4294967295.0f) - 1.0f;

    // Paul Kellet's economy filter: -3 dB per octave.
    b0 = 0.99765f * b0 + white * 0.0990460f;
    b1 = 0.96300f * b1 + white * 0.2965164f;
    b2 = 0.57000f * b2 + white * 1.0526913f;
    return b0 + b1 + b2 + white * 0.1848f;
}

TestSignal::Sample TestSignal::next() noexcept
{
    const float step = (float) (1.0 / (kRampSeconds * rate));

    // The noise moves to another channel only once it has faded out.
    const bool change = ! (sounding == wanted);
    if (change && level <= 0.0f)
    {
        sounding = wanted;
        position = 0;
    }

    const bool playing = sounding == wanted && wanted.kind != TestTarget::Kind::None;
    level = playing ? std::min (1.0f, level + step) : std::max (0.0f, level - step);
    programme = wanted.kind != TestTarget::Kind::None ? std::max (0.0f, programme - step) : std::min (1.0f, programme + step);

    Sample sample;
    sample.programme = programme;
    sample.target = sounding;

    if (playing && position == 0)
        ++bursts;

    if (level > 0.0f)
    {
        const auto burst = (std::int64_t) (kBurstSeconds * rate);
        const auto ramp = (float) (kRampSeconds * rate);
        const float edge = position < burst
                             ? std::min ({ 1.0f, (float) position / ramp, (float) (burst - 1 - position) / ramp })
                             : 0.0f;
        const float amplitude = (float) (std::pow (10.0, kLevelDb / 20.0) / kPinkRms);
        sample.noise = pink() * amplitude * edge * level;
    }

    if (playing && ++position >= (std::int64_t) (kBurstSeconds * rate) + (std::int64_t) (gapSeconds * rate))
    {
        position = 0;
        if (sequenceCount > 0 && ++wanted.index >= sequenceCount)
        {
            wanted = {};
            sequenceCount = 0;
        }
        else if (burstsLeft > 0 && --burstsLeft == 0)
        {
            wanted = {};
        }
    }

    return sample;
}

} // namespace tlos
