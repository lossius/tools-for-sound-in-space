// SPDX-FileCopyrightText: 2026 Trond Lossius
// SPDX-License-Identifier: AGPL-3.0-or-later

/** @file TrackChannels.cpp
    @brief The host orders of the layouts JUCE reorders.

    For VST3 the rows and the speaker list are those of JUCE 9.0.7 (`getSpeakerOrder` in juce_VST3Common.h); the processor
    tests compare the result with JUCE's own mapping. For AU the order is read from JUCE's table of CoreAudio layouts. */

#include "tlos/TrackChannels.h"

#include <algorithm>
#include <numeric>
#include <vector>

#if JUCE_MAC
 #include <CoreAudio/CoreAudioTypes.h>
 #include <juce_audio_basics/native/juce_CoreAudioLayouts_mac.h>
#endif

namespace
{
using Set = juce::AudioChannelSet;   ///< Short for the channel types.
using Type = Set::ChannelType;       ///< A speaker.
using Row = std::vector<Type>;       ///< A layout in the host's order.

// The speakers by their usual short names, for the tables below (left out of the documentation).
/// @cond
constexpr auto L = Set::left, R = Set::right, C = Set::centre, Lfe = Set::LFE, Ls = Set::leftSurround, Rs = Set::rightSurround,
               Lc = Set::leftCentre, Rc = Set::rightCentre, Cs = Set::centreSurround, Sl = Set::leftSurroundSide,
               Sr = Set::rightSurroundSide, Lr = Set::leftSurroundRear, Rr = Set::rightSurroundRear,
               Tfl = Set::topFrontLeft, Tfr = Set::topFrontRight, Trl = Set::topRearLeft, Trr = Set::topRearRight,
               Tsl = Set::topSideLeft, Tsr = Set::topSideRight, Lw = Set::wideLeft, Rw = Set::wideRight;
/// @endcond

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

/** @return Where VST3's speaker list puts a speaker (in the order of its bits); unknown ones come last. @param type  It. */
int vst3Rank (Type type) noexcept
{
    static constexpr Type list[] {
        L, R, C, Lfe, Ls, Rs, Lc, Rc, Cs, Sl, Sr, Set::topMiddle, Tfl, Set::topFrontCentre, Tfr, Trl, Set::topRearCentre, Trr,
        Set::LFE2, Set::discreteChannel0,   // VST3's mono speaker, where a centre is already named
        Set::ambisonicACN0, Set::ambisonicACN1, Set::ambisonicACN2, Set::ambisonicACN3,
        Tsl, Tsr, Lr, Rr, Set::bottomFrontLeft, Set::bottomFrontCentre, Set::bottomFrontRight, Set::proximityLeft,
        Set::proximityRight, Set::bottomSideLeft, Set::bottomSideRight, Set::bottomRearLeft, Set::bottomRearCentre,
        Set::bottomRearRight,
        Set::ambisonicACN4, Set::ambisonicACN5, Set::ambisonicACN6, Set::ambisonicACN7, Set::ambisonicACN8, Set::ambisonicACN9,
        Set::ambisonicACN10, Set::ambisonicACN11, Set::ambisonicACN12, Set::ambisonicACN13, Set::ambisonicACN14,
        Set::ambisonicACN15, Set::ambisonicACN16, Set::ambisonicACN17, Set::ambisonicACN18, Set::ambisonicACN19,
        Set::ambisonicACN20, Set::ambisonicACN21, Set::ambisonicACN22, Set::ambisonicACN23, Set::ambisonicACN24,
        Lw, Rw };
    return (int) (std::find (std::begin (list), std::end (list), type) - std::begin (list));
}
} // namespace

std::array<int, 64> tlos::trackChannels (const juce::AudioChannelSet& set, juce::AudioProcessor::WrapperType wrapper) noexcept
{
    std::array<int, 64> result {};
    std::iota (result.begin(), result.end(), 0);

    const bool vst3 = wrapper == juce::AudioProcessor::wrapperType_VST3;
    if ((! vst3 && wrapper != juce::AudioProcessor::wrapperType_AudioUnit) || set.isDiscreteLayout()
        || set.getAmbisonicOrder() >= 0 || set.size() > (int) result.size())
        return result;

    Row order;
    if (vst3)
    {
        for (const auto& row : vst3Rows())
        {
            Set rowSet;
            for (const auto type : row)
                rowSet.addChannel (type);
            if (rowSet == set)
                order = row;
        }
        if (order.empty())
        {
            for (const auto type : set.getChannelTypes())
                order.push_back (type);
            std::stable_sort (order.begin(), order.end(), [] (Type a, Type b) { return vst3Rank (a) < vst3Rank (b); });
        }
    }
    else
    {
       #if JUCE_MAC
        // As JUCE's AU wrapper does it: the host's order is that of the layout tag the set stands for.
        AudioChannelLayout layout {};
        layout.mChannelLayoutTag = juce::CoreAudioLayouts::toCoreAudio (set);
        for (const auto type : juce::CoreAudioLayouts::getCoreAudioLayoutChannels (layout))
            order.push_back (type);
        for (const auto type : set.getChannelTypes())
            if (std::find (order.begin(), order.end(), type) == order.end())
                return result;   // no tag names this set
       #else
        return result;
       #endif
    }

    for (int i = 0; i < set.size(); ++i)
        result[(size_t) i] = (int) (std::find (order.begin(), order.end(), set.getTypeOfChannel (i)) - order.begin());
    return result;
}
