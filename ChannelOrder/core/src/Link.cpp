// SPDX-FileCopyrightText: 2026 Trond Lossius
// SPDX-License-Identifier: AGPL-3.0-or-later

/** @file Link.cpp
    @brief The list of Before instances in one process. */

#include "channelorder/Link.h"

namespace channelorder
{

Befores& Befores::shared()
{
    static Befores befores;
    return befores;
}

Befores& Befores::afters()
{
    static Befores afters;
    return afters;
}

void Befores::setOrigin (int slot, std::uint64_t origin)
{
    const std::lock_guard lock (mutex);
    if (slot >= 0 && slot < kSlots)
    {
        slots[(size_t) slot].order.store (++copies);
        slots[(size_t) slot].origin.store (origin);
    }
}

std::uint64_t Befores::findCopyOf (std::uint64_t origin) const noexcept
{
    std::uint64_t found = 0, latest = 0;
    if (origin != 0)
        for (const auto& slot : slots)
            if (const auto id = slot.id.load(); id != 0 && slot.origin.load() == origin && slot.order.load() > latest)
            {
                found = id;
                latest = slot.order.load();
            }
    return found;
}

int Befores::claim (std::uint64_t id)
{
    const std::lock_guard lock (mutex);
    if (id == 0 || find (id) >= 0)
        return -1;

    for (int i = 0; i < kSlots; ++i)
        if (slots[(size_t) i].id.load() == 0)
        {
            slots[(size_t) i].channels.store (0);
            slots[(size_t) i].origin.store (0);
            names[(size_t) i].clear();
            slots[(size_t) i].id.store (id);
            return i;
        }
    return -1;
}

void Befores::release (int slot)
{
    const std::lock_guard lock (mutex);
    if (slot >= 0 && slot < kSlots)
    {
        slots[(size_t) slot].id.store (0);
        slots[(size_t) slot].channels.store (0);
        names[(size_t) slot].clear();
    }
}

void Befores::setName (int slot, const std::string& name)
{
    const std::lock_guard lock (mutex);
    if (slot >= 0 && slot < kSlots)
        names[(size_t) slot] = name;
}

std::vector<Before> Befores::list() const
{
    const std::lock_guard lock (mutex);
    std::vector<Before> found;
    for (int i = 0; i < kSlots; ++i)
        if (const auto id = slots[(size_t) i].id.load(); id != 0)
            found.push_back ({ id, names[(size_t) i] });
    return found;
}

int Befores::find (std::uint64_t id) const noexcept
{
    if (id != 0)
        for (int i = 0; i < kSlots; ++i)
            if (slots[(size_t) i].id.load() == id)
                return i;
    return -1;
}

std::uint64_t Befores::only() const noexcept
{
    std::uint64_t only = 0;
    for (const auto& slot : slots)
        if (const auto id = slot.id.load(); id != 0)
        {
            if (only != 0)
                return 0;
            only = id;
        }
    return only;
}

void Befores::publish (int slot, const Announced& announced) noexcept
{
    if (slot < 0 || slot >= kSlots)
        return;
    auto& s = slots[(size_t) slot];
    const auto sequence = s.sequence.load (std::memory_order_relaxed);
    s.sequence.store (sequence + 1, std::memory_order_relaxed);
    std::atomic_thread_fence (std::memory_order_release);
    for (size_t i = 0; i < (size_t) kChannels; ++i)
        s.mapping[i].store (announced.mapping[i], std::memory_order_relaxed);
    s.channels.store (announced.channels, std::memory_order_relaxed);
    s.needed.store (announced.needed, std::memory_order_relaxed);
    s.bypassed.store (announced.bypassed, std::memory_order_relaxed);
    s.sequence.store (sequence + 2, std::memory_order_release);
}

bool Befores::read (int slot, Announced& result) const noexcept
{
    if (slot < 0 || slot >= kSlots)
        return false;
    const auto& s = slots[(size_t) slot];
    const auto before = s.sequence.load (std::memory_order_acquire);
    if ((before & 1u) != 0)
        return false;

    Announced copy;
    for (size_t i = 0; i < (size_t) kChannels; ++i)
        copy.mapping[i] = s.mapping[i].load (std::memory_order_relaxed);
    copy.channels = s.channels.load (std::memory_order_relaxed);
    copy.needed = s.needed.load (std::memory_order_relaxed);
    copy.bypassed = s.bypassed.load (std::memory_order_relaxed);
    std::atomic_thread_fence (std::memory_order_acquire);

    if (s.sequence.load (std::memory_order_relaxed) != before || copy.channels == 0)
        return false;
    result = copy;
    return true;
}

} // namespace channelorder
