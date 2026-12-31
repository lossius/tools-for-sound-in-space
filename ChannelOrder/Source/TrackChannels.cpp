// SPDX-FileCopyrightText: 2026 Trond Lossius
// SPDX-License-Identifier: AGPL-3.0-or-later

/** @file TrackChannels.cpp
    @brief The host orders of the layouts JUCE reorders.

    The rows are those of JUCE 9.0.7 whose order is not JUCE's own: the VST3 ones from `getSpeakerOrder`
    (juce_VST3Common.h), the AU ones from the tags of juce_CoreAudioLayouts_mac.h. Check them when JUCE is updated. */

#include "TrackChannels.h"

#include <algorithm>
#include <numeric>
#include <vector>

namespace
{
using Set = juce::AudioChannelSet;   ///< Short for the channel types.
using Type = Set::ChannelType;       ///< A speaker.
using Row = std::vector<Type>;       ///< A layout in the host's order.

constexpr auto L = Set::left, R = Set::right, C = Set::centre, Lfe = Set::LFE, Ls = Set::leftSurround, Rs = Set::rightSurround,
               Lc = Set::leftCentre, Rc = Set::rightCentre, Cs = Set::centreSurround, Sl = Set::leftSurroundSide,
               Sr = Set::rightSurroundSide, Lr = Set::leftSurroundRear, Rr = Set::rightSurroundRear,
               Tfl = Set::topFrontLeft, Tfr = Set::topFrontRight, Trl = Set::topRearLeft, Trr = Set::topRearRight,
               Tsl = Set::topSideLeft, Tsr = Set::topSideRight, Lw = Set::wideLeft, Rw = Set::wideRight;

/** @return The VST3 layouts that are not in VST3's speaker bit order. */
const std::vector<Row>& vst3Rows()
{
    static const std::vector<Row> rows {
        { L, R, C, Lr, Rr, Sl, Sr },
        { L, R, C, Lfe, Lr, Rr, Sl, Sr },
        { L, R, C, Lr, Rr, Sl, Sr, Tsl, Tsr },
        { L, R, C, Lfe, Lr, Rr, Sl, Sr, Tsl, Tsr },
        { L, R, C, Lr, Rr, Sl, Sr, Tfl, Tfr, Trl, Trr },
        { L, R, C, Lfe, Lr, Rr, Sl, Sr, Tfl, Tfr, Trl, Trr },
        { L, R, C, Lr, Rr, Sl, Sr, Tfl, Tfr, Trl, Trr, Tsl, Tsr },
        { L, R, C, Lfe, Lr, Rr, Sl, Sr, Tfl, Tfr, Trl, Trr, Tsl, Tsr },
        { L, R, C, Lr, Rr, Sl, Sr, Tfl, Tfr, Trl, Trr, Lw, Rw },
        { L, R, C, Lfe, Lr, Rr, Sl, Sr, Tfl, Tfr, Trl, Trr, Lw, Rw },
        { L, R, C, Lr, Rr, Sl, Sr, Tfl, Tfr, Trl, Trr, Tsl, Tsr, Lw, Rw },
        { L, R, C, Lfe, Lr, Rr, Sl, Sr, Tfl, Tfr, Trl, Trr, Tsl, Tsr, Lw, Rw } };
    return rows;
}

/** @return The AU layouts that are not in JUCE's order. */
const std::vector<Row>& auRows()
{
    static const std::vector<Row> rows {
        { L, R, Ls, Rs, C, Cs },
        { Sl, Sr, L, R, Ls, Rs },
        { Sl, Sr, L, R, Ls, Rs, Lfe },
        { L, R, Sl, Sr, C, Lr, Rr },
        { L, R, Ls, Rs, C, Lc, Rc },
        { L, R, Lr, Rr, C },
        { L, R, Lr, Rr, C, Cs },
        { L, R, Ls, Rs, C, Cs, Lw, Rw },
        { L, R, C, Lfe, Sl, Sr, Lr, Rr, Tfl, Tfr, Trl, Trr },
        { L, R, C, Lfe, Sl, Sr, Lr, Rr, Lw, Rw, Tfl, Tfr, Tsl, Tsr, Trl, Trr } };
    return rows;
}

/** @return Where VST3's speaker list puts a speaker; speakers not listed come last, as they come. @param type  It. */
int vst3Rank (Type type) noexcept
{
    static constexpr Type list[] { L, R, C, Lfe, Ls, Rs, Lc, Rc, Cs, Sl, Sr, Set::topMiddle, Tfl, Set::topFrontCentre, Tfr,
                                   Trl, Set::topRearCentre, Trr, Set::LFE2, Tsl, Tsr, Lr, Rr };
    return (int) (std::find (std::begin (list), std::end (list), type) - std::begin (list));
}
} // namespace

std::array<int, 64> trackChannels (const juce::AudioChannelSet& set, juce::AudioProcessor::WrapperType wrapper) noexcept
{
    std::array<int, 64> result {};
    std::iota (result.begin(), result.end(), 0);

    const bool vst3 = wrapper == juce::AudioProcessor::wrapperType_VST3;
    if ((! vst3 && wrapper != juce::AudioProcessor::wrapperType_AudioUnit) || set.isDiscreteLayout()
        || set.getAmbisonicOrder() >= 0 || set.size() > (int) result.size())
        return result;

    Row order;
    for (const auto& row : vst3 ? vst3Rows() : auRows())
    {
        Set rowSet;
        for (const auto type : row)
            rowSet.addChannel (type);
        if (rowSet == set)
        {
            order = row;
            break;
        }
    }

    if (order.empty())
    {
        if (! vst3)
            return result;
        for (const auto type : set.getChannelTypes())
            order.push_back (type);
        std::stable_sort (order.begin(), order.end(), [] (Type a, Type b) { return vst3Rank (a) < vst3Rank (b); });
    }

    for (int i = 0; i < set.size(); ++i)
        result[(size_t) i] = (int) (std::find (order.begin(), order.end(), set.getTypeOfChannel (i)) - order.begin());
    return result;
}
