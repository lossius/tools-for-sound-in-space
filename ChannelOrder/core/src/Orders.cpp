// SPDX-FileCopyrightText: 2026 Trond Lossius
// SPDX-License-Identifier: AGPL-3.0-or-later

/** @file Orders.cpp
    @brief The tables of speaker orders (sources: docs/superpowers/specs/2026-12-31-channelorder-design.md). */

#include "channelorder/Orders.h"

#include <utility>

namespace channelorder
{

namespace
{
using enum Speaker;
// The tables themselves; the spec lists each row and where it was seen (left out of the documentation).
/// @cond
constexpr Speaker f51_0[] { L, R, C, LFE, Ls, Rs };
constexpr Speaker f51_1[] { L, C, R, Ls, Rs, LFE };
constexpr Speaker f51_2[] { L, R, Ls, Rs, C, LFE };
constexpr Order f51[] {
    { "L R C LFE Ls Rs", f51_0 },
    { "L C R Ls Rs LFE", f51_1 },
    { "L R Ls Rs C LFE", f51_2 } };

constexpr Speaker f71_0[] { L, R, C, LFE, Lss, Rss, Lrs, Rrs };
constexpr Speaker f71_1[] { L, R, C, LFE, Lrs, Rrs, Lss, Rss };
constexpr Speaker f71_2[] { L, C, R, Lss, Rss, Lrs, Rrs, LFE };
constexpr Order f71[] {
    { "L R C LFE \xc2\xb7 sides \xc2\xb7 rears", f71_0 },
    { "L R C LFE \xc2\xb7 rears \xc2\xb7 sides", f71_1 },
    { "L C R \xc2\xb7 sides \xc2\xb7 rears \xc2\xb7 LFE", f71_2 } };

constexpr Speaker f514_0[] { L, R, C, LFE, Ls, Rs, Ltf, Rtf, Ltr, Rtr };
constexpr Speaker f514_1[] { L, R, C, LFE, Ltf, Rtf, Ltr, Rtr, Ls, Rs };
constexpr Order f514[] {
    { "L R C LFE Ls Rs \xc2\xb7 tops", f514_0 },
    { "L R C LFE \xc2\xb7 tops \xc2\xb7 Ls Rs", f514_1 } };

constexpr Speaker f712_0[] { L, R, C, LFE, Lss, Rss, Lrs, Rrs, Ltm, Rtm };
constexpr Order f712[] {
    { "L R C LFE \xc2\xb7 sides \xc2\xb7 rears \xc2\xb7 tops", f712_0 } };

constexpr Speaker f714_0[] { L, R, C, LFE, Lss, Rss, Lrs, Rrs, Ltf, Rtf, Ltr, Rtr };
constexpr Speaker f714_1[] { L, R, C, LFE, Lss, Rss, Ltf, Rtf, Ltr, Rtr, Lrs, Rrs };
constexpr Speaker f714_2[] { L, R, C, LFE, Lrs, Rrs, Lss, Rss, Ltf, Rtf, Ltr, Rtr };
constexpr Speaker f714_3[] { L, C, R, Lss, Rss, Lrs, Rrs, LFE, Ltf, Rtf, Ltr, Rtr };
constexpr Order f714[] {
    { "L R C LFE \xc2\xb7 sides \xc2\xb7 rears \xc2\xb7 tops", f714_0 },
    { "L R C LFE \xc2\xb7 sides \xc2\xb7 tops \xc2\xb7 rears", f714_1 },
    { "L R C LFE \xc2\xb7 rears \xc2\xb7 sides \xc2\xb7 tops", f714_2 },
    { "L C R \xc2\xb7 sides \xc2\xb7 rears \xc2\xb7 LFE \xc2\xb7 tops", f714_3 } };

constexpr Speaker f716_0[] { L, R, C, LFE, Lss, Rss, Ltf, Rtf, Ltr, Rtr, Lrs, Rrs, Ltm, Rtm };
constexpr Order f716[] {
    { "L R C LFE \xc2\xb7 sides \xc2\xb7 front tops \xc2\xb7 rear tops \xc2\xb7 rears \xc2\xb7 middle tops", f716_0 } };

constexpr Speaker f916_0[] { L, R, C, LFE, Lw, Rw, Lss, Rss, Lrs, Rrs, Ltf, Rtf, Ltm, Rtm, Ltr, Rtr };
constexpr Speaker f916_1[] { L, R, C, LFE, Lss, Rss, Lrs, Rrs, Lw, Rw, Ltf, Rtf, Ltm, Rtm, Ltr, Rtr };
constexpr Speaker f916_2[] { L, R, C, LFE, Lss, Rss, Ltf, Rtf, Ltr, Rtr, Lrs, Rrs, Lw, Rw, Ltm, Rtm };
constexpr Speaker f916_3[] { L, R, C, LFE, Lrs, Rrs, Lss, Rss, Lw, Rw, Ltf, Rtf, Ltr, Rtr, Ltm, Rtm };
constexpr Speaker f916_4[] { L, R, C, LFE, Lrs, Rrs, Lss, Rss, Ltf, Rtf, Ltr, Rtr, Ltm, Rtm, Lw, Rw };
constexpr Order f916[] {
    { "L R C LFE \xc2\xb7 wides \xc2\xb7 sides \xc2\xb7 rears \xc2\xb7 tops", f916_0 },
    { "L R C LFE \xc2\xb7 sides \xc2\xb7 rears \xc2\xb7 wides \xc2\xb7 tops", f916_1 },
    { "L R C LFE \xc2\xb7 sides \xc2\xb7 front tops \xc2\xb7 rear tops \xc2\xb7 rears \xc2\xb7 wides \xc2\xb7 middle tops", f916_2 },
    { "L R C LFE \xc2\xb7 rears \xc2\xb7 sides \xc2\xb7 wides \xc2\xb7 front tops \xc2\xb7 rear tops \xc2\xb7 middle tops", f916_3 },
    { "L R C LFE \xc2\xb7 rears \xc2\xb7 sides \xc2\xb7 front tops \xc2\xb7 rear tops \xc2\xb7 middle tops \xc2\xb7 wides", f916_4 } };

constexpr Format kFormats[] {
    { "5.1", f51 },
    { "7.1", f71 },
    { "5.1.4", f514 },
    { "7.1.2", f712 },
    { "7.1.4", f714 },
    { "7.1.6", f716 },
    { "9.1.6", f916 } };
/// @endcond
} // namespace

const char* labelOf (Speaker speaker) noexcept
{
    static constexpr const char* labels[] { "L", "R", "C", "LFE", "Ls", "Rs", "Lss", "Rss", "Lrs",
                                            "Rrs", "Lw", "Rw", "Ltf", "Rtf", "Ltm", "Rtm", "Ltr", "Rtr" };
    return labels[static_cast<std::size_t> (speaker)];
}

std::span<const Format> formats() noexcept { return kFormats; }

Mapping identity() noexcept
{
    Mapping result {};
    for (int i = 0; i < kChannels; ++i)
        result[(std::size_t) i] = (std::uint8_t) i;
    return result;
}

Mapping between (const Order& from, const Order& to) noexcept
{
    auto result = identity();
    for (std::size_t out = 0; out < to.speakers.size(); ++out)
        for (std::size_t in = 0; in < from.speakers.size(); ++in)
            if (from.speakers[in] == to.speakers[out])
                result[out] = (std::uint8_t) in;
    return result;
}

Mapping inverse (const Mapping& mapping) noexcept
{
    Mapping result = identity();
    for (std::size_t i = 0; i < mapping.size(); ++i)
        result[mapping[i] % kChannels] = (std::uint8_t) i;
    return result;
}

void assign (Mapping& mapping, int output, int input) noexcept
{
    if (output < 0 || output >= kChannels || input < 0 || input >= kChannels)
        return;
    for (auto& taken : mapping)
        if (taken == input)
        {
            std::swap (taken, mapping[(std::size_t) output]);
            return;
        }
}

bool isPermutation (const Mapping& mapping) noexcept
{
    std::array<bool, kChannels> seen {};
    for (const auto input : mapping)
    {
        if (input >= kChannels || seen[input])
            return false;
        seen[input] = true;
    }
    return true;
}

} // namespace channelorder
