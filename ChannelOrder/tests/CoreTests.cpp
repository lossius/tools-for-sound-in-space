// SPDX-FileCopyrightText: 2026 Trond Lossius
// SPDX-License-Identifier: AGPL-3.0-or-later

/** @file CoreTests.cpp
    @brief Tests of the speaker orders and the permutations between them. */

#include "channelorder/Link.h"
#include "channelorder/Orders.h"

#include <algorithm>
#include <cstdio>
#include <string>
#include <thread>
#include <vector>

using namespace channelorder;

static int failures = 0;   ///< Number of failed checks.

/** Counts and prints a failed condition, and carries on with the next check. */
#define CHECK(cond)                                                          \
    do {                                                                     \
        if (! (cond)) {                                                      \
            std::printf ("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond);     \
            ++failures;                                                      \
        }                                                                    \
    } while (false)

/** @return An order by its format's name and index. @param format  E.g. "7.1.4". @param index  The order. */
static const Order& order (const std::string& format, std::size_t index)
{
    for (const auto& f : formats())
        if (format == f.name)
            return f.orders[index];
    std::printf ("no format %s\n", format.c_str());
    return formats()[0].orders[0];
}

/** @return The speakers of an order, sorted. @param o  The order. */
static std::vector<Speaker> sortedSpeakers (const Order& o)
{
    std::vector<Speaker> result (o.speakers.begin(), o.speakers.end());
    std::sort (result.begin(), result.end());
    return result;
}

/** Every order of a format has the same speakers once each, and goes there and back. */
static void testTables()
{
    CHECK (formats().size() == 7);
    for (const auto& f : formats())
    {
        CHECK (! f.orders.empty() && f.orders.size() <= kMaxOrders);
        for (const auto& o : f.orders)
        {
            const auto speakers = sortedSpeakers (o);
            CHECK (speakers == sortedSpeakers (f.orders[0]));
            CHECK (std::adjacent_find (speakers.begin(), speakers.end()) == speakers.end());
            CHECK (isPermutation (between (f.orders[0], o)));
            CHECK (inverse (between (f.orders[0], o)) == between (o, f.orders[0]));
        }
    }
    CHECK (std::string (labelOf (Speaker::Ltf)) == "Ltf" && std::string (labelOf (Speaker::LFE)) == "LFE");
    CHECK (std::string (order ("7.1.4", 0).name) == "L R C LFE \xc2\xb7 sides \xc2\xb7 rears \xc2\xb7 tops");
    CHECK (order ("9.1.6", 0).speakers.size() == 16 && order ("7.1.6", 0).speakers.size() == 14);

    // Eventide Blackhole Immersive's default on a 16-channel track.
    bool blackhole = false;
    for (const auto& f : formats())
        for (const auto& o : f.orders)
        {
            std::string names;
            for (const auto speaker : o.speakers)
                names += std::string (labelOf (speaker)) + " ";
            blackhole = blackhole || names == "L R C LFE Lrs Rrs Lss Rss Ltf Rtf Ltr Rtr Ltm Rtm Lw Rw ";
        }
    CHECK (blackhole);
}

/** Outputs take the input with the same label; assigning swaps. */
static void testMappings()
{
    // 7.1.4 from sides, tops, rears to sides, rears, tops.
    const auto m = between (order ("7.1.4", 1), order ("7.1.4", 0));
    CHECK (m[0] == 0 && m[6] == 10 && m[7] == 11 && m[8] == 6 && m[11] == 9 && m[12] == 12 && m[63] == 63);

    auto custom = identity();
    assign (custom, 0, 4);
    CHECK (custom[0] == 4 && custom[4] == 0 && isPermutation (custom));
    assign (custom, 64, 0);   // out of range: ignored
    assign (custom, 1, -1);
    CHECK (custom[1] == 1 && isPermutation (custom));

    auto broken = identity();
    broken[3] = 5;
    CHECK (! isPermutation (broken));
}

/** Befores are found by identity, the only one is found without it, and what they publish reads back whole. */
static void testBefores()
{
    Befores befores;
    Announced a;
    CHECK (befores.only() == 0 && befores.list().empty() && ! befores.read (-1, a));
    const int slot = befores.claim (11);
    CHECK (slot >= 0 && befores.claim (11) == -1 && befores.claim (0) == -1);
    CHECK (befores.only() == 11 && befores.find (11) == slot);
    CHECK (! befores.read (slot, a));   // nothing published yet

    auto swapped = identity();
    assign (swapped, 0, 1);
    befores.publish (slot, { swapped, 12, 12, true });
    CHECK (befores.read (slot, a) && a.mapping == swapped && a.channels == 12 && a.needed == 12 && a.bypassed);

    const int second = befores.claim (22);
    befores.setName (second, "Atmos master");
    CHECK (befores.only() == 0);
    const auto list = befores.list();
    CHECK (list.size() == 2 && list[1].id == 22 && list[1].name == "Atmos master");
    befores.release (slot);
    CHECK (befores.only() == 22 && befores.find (11) == -1 && ! befores.read (slot, a));
    CHECK (befores.claim (33) == slot && ! befores.read (slot, a));   // a reused slot starts empty
}

/** A reader never sees half of one mapping and half of another. */
static void testNoTearing()
{
    Befores befores;
    const int slot = befores.claim (1);
    auto reversed = identity();
    for (int i = 0; i < kChannels / 2; ++i)
        assign (reversed, i, kChannels - 1 - i);
    befores.publish (slot, { identity(), 64, 64, false });

    std::thread writer ([&] {
        for (int i = 0; i < 100000; ++i)
            befores.publish (slot, { (i & 1) != 0 ? reversed : identity(), 64, 64, false });
    });
    int torn = 0;
    for (int i = 0; i < 100000; ++i)
        if (Announced a; befores.read (slot, a) && a.mapping != identity() && a.mapping != reversed)
            ++torn;
    writer.join();
    CHECK (torn == 0);
}

/** Runs the tests. @return 0 if all passed. */
int main()
{
    testTables();
    testMappings();
    testBefores();
    testNoTearing();
    if (failures == 0)
        std::printf ("All tests passed\n");
    return failures == 0 ? 0 : 1;
}
