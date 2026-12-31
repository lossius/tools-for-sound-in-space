// SPDX-FileCopyrightText: 2026 Trond Lossius
// SPDX-License-Identifier: AGPL-3.0-or-later

/** @file Link.h
    @brief The list of Before instances in one process, which an After instance follows. */

#pragma once

#include "channelorder/Orders.h"

#include <array>
#include <atomic>
#include <cstdint>
#include <mutex>
#include <string>
#include <vector>

namespace channelorder
{

/** What a Before is doing. */
struct Announced
{
    Mapping mapping {};      ///< The reordering it applies (or would, while bypassed).
    int channels = 0;        ///< Channels of its track.
    int needed = 0;          ///< Channels the order needs; 0 for a custom one.
    bool bypassed = false;   ///< Whether the host has it bypassed.
};

/** A Before as shown in a menu. */
struct Before
{
    std::uint64_t id = 0;   ///< Its identity.
    std::string name;       ///< The name of its track; may be empty.
};

/** The Befores of this process, in fixed slots.

    Claiming, releasing, naming and listing are for the message thread. Publishing, reading and finding are
    lock-free and may be used on the audio thread. One thread at a time may publish to a slot. */
class Befores
{
public:
    static constexpr int kSlots = 32;   ///< Most Befores at once.

    /** @return The list of this process. */
    static Befores& shared();

    /** @return The After instances of this process: only their identities are kept, to tell a copy apart. */
    static Befores& afters();

    /** Takes a slot for an identity. @param id  Not 0. @return The slot, or -1 if the identity is taken or no slot is free. */
    int claim (std::uint64_t id);

    /** Frees a slot. @param slot  From claim(); -1 is ignored. */
    void release (int slot);

    /** Sets the name of a slot. @param slot  From claim(). @param name  The track's name. */
    void setName (int slot, const std::string& name);

    /** Notes that a Before is a copy (a duplicated track). @param slot  From claim(). @param origin  The identity it was copied with. */
    void setOrigin (int slot, std::uint64_t origin);

    /** @return The identity of the latest Before copied from another, or 0. @param origin  The other's identity. */
    std::uint64_t findCopyOf (std::uint64_t origin) const noexcept;

    /** @return The Befores, in the order of their slots. */
    std::vector<Before> list() const;

    /** @return The slot of an identity, or -1. @param id  The identity. */
    int find (std::uint64_t id) const noexcept;

    /** @return The identity of the only Before, or 0 if there is none or more than one. */
    std::uint64_t only() const noexcept;

    /** Says what a Before is doing. @param slot  From claim(). @param announced  What it does; channels not 0. */
    void publish (int slot, const Announced& announced) noexcept;

    /** Reads what a slot does. @param slot  A slot. @param result  Filled only on success.
        @return False for no slot, one with nothing published, or one being written. */
    bool read (int slot, Announced& result) const noexcept;

private:
    /** One Before. */
    struct Slot
    {
        std::atomic<std::uint64_t> id { 0 };         ///< 0 = free.
        std::atomic<std::uint64_t> origin { 0 };     ///< The identity this one was copied with, or 0.
        std::atomic<std::uint64_t> order { 0 };      ///< When it was noted as a copy: larger is later.
        std::atomic<std::uint32_t> sequence { 0 };   ///< Odd while being written.
        std::array<std::atomic<std::uint8_t>, kChannels> mapping {};   ///< The reordering.
        std::atomic<int> channels { 0 };             ///< 0 = nothing published.
        std::atomic<int> needed { 0 };               ///< See Announced.
        std::atomic<bool> bypassed { false };        ///< See Announced.
    };

    std::array<Slot, kSlots> slots;            ///< The Befores.
    std::array<std::string, kSlots> names;     ///< Their names (guarded by `mutex`).
    std::uint64_t copies = 0;                  ///< Copies noted so far (guarded by `mutex`).
    mutable std::mutex mutex;                  ///< For claiming and naming.
};

} // namespace channelorder
