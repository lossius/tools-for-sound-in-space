// SPDX-FileCopyrightText: 2026 Trond Lossius
// SPDX-License-Identifier: AGPL-3.0-or-later

/** @file Detector.cpp
    @brief Turns the announced test channel and the levels that arrive into a channel map. */

#include "channelcheck/Detector.h"

#include <algorithm>
#include <cmath>

namespace channelcheck
{

void Detector::clear() noexcept
{
    for (auto& row : levels)
        for (auto& l : row)
            l.store (kNothing);
    for (auto& t : tested)
        t.store (false);
    gathered.fill (0.0f);
    listening = {};
    changes.fetch_add (1);
}

void Detector::update (const Announcement& a, const float* peaks, int channels, int samples, double sampleRate) noexcept
{
    const double seconds = sampleRate > 0.0 ? (double) samples / sampleRate : 0.0;
    channels = std::min (channels, tlos::kMaxChannels);

    if (a.pass != pass)
    {
        clear();
        pass = a.pass;
    }

    // A new burst: what was gathered belongs to the one before.
    if (a.channel >= 0 && a.channel < tlos::kMaxChannels && (listening.channel != a.channel || listening.burst != a.burst))
    {
        finish();
        listening = a;
        gathered.fill (0.0f);
    }

    if (a.channel >= 0)
        tail = 0.0;
    else
        tail += seconds;

    const bool testing = listening.channel >= 0 && tail <= kTailSeconds;
    if (testing)
    {
        for (int ch = 0; ch < channels; ++ch)
            gathered[(size_t) ch] = std::max (gathered[(size_t) ch], peaks[ch]);
    }
    else
    {
        if (listening.channel >= 0)
        {
            finish();
            listening = {};
        }

        const float floor = std::pow (10.0f, kFloorDb / 20.0f);
        const bool heard = std::any_of (peaks, peaks + channels, [floor] (float p) { return p > floor; });
        sinceOther = heard ? 0.0 : sinceOther + seconds;
        otherSound.store (sinceOther < 1.0);
    }
}

void Detector::finish() noexcept
{
    if (listening.channel < 0)
        return;

    const float loudest = *std::max_element (gathered.begin(), gathered.end());
    const auto sent = (size_t) listening.channel;
    for (size_t ch = 0; ch < gathered.size(); ++ch)
    {
        float value = kNothing;
        if (gathered[ch] > 0.0f && 20.0f * std::log10 (gathered[ch]) > kFloorDb)
        {
            const float relative = 20.0f * std::log10 (gathered[ch] / loudest);
            if (relative >= -kWindowDb)
                value = relative;
        }
        levels[sent][ch].store (value);
    }
    tested[sent].store (true);
    changes.fetch_add (1);
}

} // namespace channelcheck
