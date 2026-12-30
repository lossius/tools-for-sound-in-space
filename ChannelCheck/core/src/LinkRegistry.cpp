// SPDX-FileCopyrightText: 2026 Trond Lossius
// SPDX-License-Identifier: AGPL-3.0-or-later

/** @file LinkRegistry.cpp
    @brief The list of sending instances in one process. */

#include "channelcheck/LinkRegistry.h"

namespace channelcheck
{

LinkRegistry& LinkRegistry::shared()
{
    static LinkRegistry registry;
    return registry;
}

int LinkRegistry::claim (std::uint64_t id)
{
    const std::lock_guard lock (mutex);
    if (id == 0 || find (id) >= 0)
        return -1;

    for (int i = 0; i < kSlots; ++i)
        if (slots[(size_t) i].id.load() == 0)
        {
            slots[(size_t) i].announcement.store (0);
            names[(size_t) i].clear();
            slots[(size_t) i].id.store (id);
            return i;
        }
    return -1;
}

void LinkRegistry::release (int slot)
{
    const std::lock_guard lock (mutex);
    if (slot >= 0 && slot < kSlots)
    {
        slots[(size_t) slot].id.store (0);
        slots[(size_t) slot].announcement.store (0);
        names[(size_t) slot].clear();
    }
}

void LinkRegistry::setName (int slot, const std::string& name)
{
    const std::lock_guard lock (mutex);
    if (slot >= 0 && slot < kSlots)
        names[(size_t) slot] = name;
}

std::vector<LinkRegistry::Sender> LinkRegistry::senders() const
{
    const std::lock_guard lock (mutex);
    std::vector<Sender> found;
    for (int i = 0; i < kSlots; ++i)
        if (const auto id = slots[(size_t) i].id.load(); id != 0)
            found.push_back ({ id, names[(size_t) i] });
    return found;
}

void LinkRegistry::publish (int slot, const Announcement& a) noexcept
{
    if (slot < 0 || slot >= kSlots)
        return;
    const std::uint64_t packed = (std::uint64_t) (a.channel + 1) & 0xffu;
    slots[(size_t) slot].announcement.store (packed | ((std::uint64_t) (a.burst & 0xfffffffu) << 8) | ((std::uint64_t) (a.pass & 0x7ffffffu) << 36)
                                         | ((std::uint64_t) (a.all ? 1 : 0) << 63));
}

int LinkRegistry::find (std::uint64_t id) const noexcept
{
    if (id != 0)
        for (int i = 0; i < kSlots; ++i)
            if (slots[(size_t) i].id.load() == id)
                return i;
    return -1;
}

std::uint64_t LinkRegistry::onlySender() const noexcept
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

Announcement LinkRegistry::read (int slot) const noexcept
{
    if (slot < 0 || slot >= kSlots)
        return {};
    const auto packed = slots[(size_t) slot].announcement.load();
    return { (int) (packed & 0xffu) - 1, (std::uint32_t) ((packed >> 8) & 0xfffffffu), (std::uint32_t) ((packed >> 36) & 0x7ffffffu), (packed >> 63) != 0 };
}

void LinkRegistry::requestPass (std::uint64_t id) noexcept
{
    if (const int slot = find (id); slot >= 0)
        slots[(size_t) slot].requests.fetch_add (1);
}

std::uint32_t LinkRegistry::passRequests (int slot) const noexcept
{
    return slot >= 0 && slot < kSlots ? slots[(size_t) slot].requests.load() : 0;
}

} // namespace channelcheck
