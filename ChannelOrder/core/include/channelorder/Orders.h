// SPDX-FileCopyrightText: 2026 Trond Lossius
// SPDX-License-Identifier: AGPL-3.0-or-later

/** @file Orders.h
    @brief The speaker orders of the named formats, and the permutations between channel orders. */

#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace channelorder
{

/** A speaker, by its label. */
enum class Speaker : std::uint8_t { L, R, C, LFE, Ls, Rs, Lss, Rss, Lrs, Rrs, Lw, Rw, Ltf, Rtf, Ltm, Rtm, Ltr, Rtr };

/** Most channels. */
inline constexpr int kChannels = 64;

/** Most orders one format offers. */
inline constexpr std::size_t kMaxOrders = 8;

/** @return The label as shown, e.g. "Ltf". @param speaker  The speaker. */
const char* labelOf (Speaker speaker) noexcept;

/** One order of a format's speakers. */
struct Order
{
    const char* name;                    ///< Its blocks, in UTF-8: the name is the content.
    std::span<const Speaker> speakers;   ///< The speaker of each channel.
};

/** A speaker format and the orders it comes in. */
struct Format
{
    const char* name;                ///< E.g. "7.1.4".
    std::span<const Order> orders;   ///< The first is the one a new choice starts with.
};

/** @return The named formats. */
std::span<const Format> formats() noexcept;

/** Which input each output takes: element i is the zero-based input of output i. Always a permutation. */
using Mapping = std::array<std::uint8_t, kChannels>;

/** @return The mapping that changes nothing. */
Mapping identity() noexcept;

/** @return The mapping that turns one order into another of the same format; other channels pass through.
    @param from  The order the signal arrives in. @param to  The order it leaves in. */
Mapping between (const Order& from, const Order& to) noexcept;

/** @return The mapping that undoes one. @param mapping  A permutation. */
Mapping inverse (const Mapping& mapping) noexcept;

/** Gives an output an input; the output that had it takes the old one. Values out of range are ignored.
    @param mapping  A permutation, changed in place. @param output  The output. @param input  The input. */
void assign (Mapping& mapping, int output, int input) noexcept;

/** @return Whether every input is taken exactly once. @param mapping  The mapping. */
bool isPermutation (const Mapping& mapping) noexcept;

} // namespace channelorder
