// SPDX-FileCopyrightText: 2026 Trond Lossius
// SPDX-License-Identifier: AGPL-3.0-or-later

/** @file LinkRegistry.h
    @brief The list of sending instances in one process, through which a returning instance follows a test. */

#pragma once

#include <array>
#include <atomic>
#include <cstdint>
#include <mutex>
#include <string>
#include <vector>

namespace channelcheck
{

/** What a sending instance is testing. */
struct Announcement
{
    int channel = -1;          ///< Zero-based channel, -1 while nothing is tested.
    std::uint32_t burst = 0;   ///< Number of the current burst: a new one for every burst.
    std::uint32_t pass = 0;    ///< Number of the pass through all channels; a new one starts a new map.
    bool all = false;          ///< Whether a pass through all channels is running.
};

/** The sending instances of this process, in fixed slots.

    Claiming, releasing and naming are for the message thread. Publishing, reading and the pass requests
    are lock-free and may be used on the audio thread. */
class LinkRegistry
{
public:
    static constexpr int kSlots = 32;   ///< Most sending instances at once.

    /** A sending instance as shown in a menu. */
    struct Sender
    {
        std::uint64_t id = 0;   ///< Its identity.
        std::string name;       ///< The name of its track; may be empty.
    };

    /** @return The registry of this process. */
    static LinkRegistry& shared();

    /** Takes a slot for an identity. @param id  Not 0. @return The slot, or -1 if the identity is taken or no slot is free. */
    int claim (std::uint64_t id);

    /** Frees a slot. @param slot  From claim(); -1 is ignored. */
    void release (int slot);

    /** Sets the name of a slot. @param slot  From claim(). @param name  The track's name. */
    void setName (int slot, const std::string& name);

    /** @return The senders, in the order of their slots. */
    std::vector<Sender> senders() const;

    /** Audio thread. Says what a sender is testing. @param slot  From claim(). @param announcement  The test. */
    void publish (int slot, const Announcement& announcement) noexcept;

    /** Audio thread. @return The slot of an identity, or -1. @param id  The identity. */
    int find (std::uint64_t id) const noexcept;

    /** Audio thread. @return The identity of the only sender, or 0 if there is none or more than one. */
    std::uint64_t onlySender() const noexcept;

    /** @return What a slot is testing. @param slot  A slot; -1 gives nothing. */
    Announcement read (int slot) const noexcept;

    /** Asks a sender to test all its channels. @param id  Its identity. */
    void requestPass (std::uint64_t id) noexcept;

    /** @return How many passes a slot has been asked for. @param slot  From claim(). */
    std::uint32_t passRequests (int slot) const noexcept;

private:
    /** One sender. */
    struct Slot
    {
        std::atomic<std::uint64_t> id { 0 };          ///< 0 = free.
        std::atomic<std::uint64_t> announcement { 0 };   ///< Channel + 1 (8 bits), burst (28 bits), pass (27 bits), all (1 bit).
        std::atomic<std::uint32_t> requests { 0 };    ///< Passes asked for.
    };

    std::array<Slot, kSlots> slots;            ///< The senders.
    std::array<std::string, kSlots> names;     ///< Their names (guarded by `mutex`).
    mutable std::mutex mutex;                  ///< For claiming and naming.
};

} // namespace channelcheck
