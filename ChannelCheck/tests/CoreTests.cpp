// SPDX-FileCopyrightText: 2026 Trond Lossius
// SPDX-License-Identifier: AGPL-3.0-or-later

/** @file CoreTests.cpp
    @brief Tests of the sender list and of how a channel map is made. */

#include "channelcheck/Detector.h"
#include "channelcheck/LinkRegistry.h"

#include <cstdio>
#include <vector>

static int failures = 0;   ///< Number of failed checks.

/** Counts and prints a failed condition, and carries on with the next check. */
#define CHECK(cond)                                                          \
    do {                                                                     \
        if (! (cond)) {                                                      \
            std::printf ("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond);     \
            ++failures;                                                      \
        }                                                                    \
    } while (false)

/** Senders are found by identity, the only one is found without it, and passes can be requested. */
static void testRegistry()
{
    channelcheck::LinkRegistry registry;
    CHECK (registry.onlySender() == 0 && registry.senders().empty());
    const int a = registry.claim (11);
    CHECK (a >= 0 && registry.claim (11) == -1 && registry.claim (0) == -1);
    CHECK (registry.onlySender() == 11 && registry.find (11) == a);
    const int b = registry.claim (22);
    registry.setName (b, "Atmos master");
    CHECK (b >= 0 && registry.onlySender() == 0);
    const auto senders = registry.senders();
    CHECK (senders.size() == 2 && senders[1].id == 22 && senders[1].name == "Atmos master");

    registry.publish (b, { 63, 12345, 7, true });
    const auto read = registry.read (b);
    CHECK (read.channel == 63 && read.burst == 12345 && read.pass == 7 && read.all);
    registry.publish (b, {});
    CHECK (registry.read (b).channel == -1 && registry.read (-1).channel == -1);

    registry.requestPass (22);
    CHECK (registry.passRequests (b) == 1 && registry.passRequests (a) == 0);
    registry.release (a);
    registry.release (-1);
    CHECK (registry.onlySender() == 22 && registry.find (11) == -1);

    for (int i = 0; i < channelcheck::LinkRegistry::kSlots; ++i)
        registry.claim (100 + (std::uint64_t) i);
    CHECK (registry.claim (999) == -1);   // full
}

/** A map from reordered, delayed and spread returns. */
static void testDetector()
{
    constexpr double rate = 48000.0;
    constexpr int block = 4800;   // 0.1 s
    static channelcheck::Detector detector;
    std::vector<float> peaks (8, 0.0f);

    /** Feeds blocks with the given announcement; `loud` sets peaks from the block numbered `from` on. */
    const auto feed = [&] (channelcheck::Announcement a, int blocks, int from, std::vector<std::pair<int, float>> loud)
    {
        for (int i = 0; i < blocks; ++i)
        {
            peaks.assign (8, 0.0f);
            if (i >= from && i < from + 7)
                for (const auto& [ch, peak] : loud)
                    peaks[(size_t) ch] = peak;
            detector.update (a, peaks.data(), 8, block, rate);
        }
    };

    // Channel 0 comes back on 2 after 0.5 s; channel 1 is spread over 4 and 5 (one of them 6 dB down), with a faint leak on 7.
    feed ({ 0, 1, 1 }, 17, 5, { { 2, 0.2f } });
    CHECK (! detector.isTested (0));
    feed ({ 1, 2, 1 }, 17, 2, { { 4, 0.2f }, { 5, 0.1f }, { 7, 0.002f } });
    CHECK (detector.isTested (0) && detector.cameBack (0, 2) && ! detector.cameBack (0, 0) && detector.level (0, 2) == 0.0f);

    // Channel 2 comes back nowhere. The last one is finished some time after the test stops.
    feed ({ 2, 3, 1 }, 17, 0, {});
    CHECK (detector.cameBack (1, 4) && detector.cameBack (1, 5) && ! detector.cameBack (1, 7));
    CHECK (detector.level (1, 5) < -5.0f && detector.level (1, 5) > -7.0f);
    feed ({ -1, 3, 1 }, 14, 0, {});
    bool any = false;
    for (int ch = 0; ch < 8; ++ch)
        any = any || detector.cameBack (2, ch);
    CHECK (detector.isTested (2) && ! any && ! detector.hearsOtherSound());

    // Sound while nothing is tested is reported; a new pass clears the map.
    feed ({ -1, 3, 1 }, 1, 0, { { 3, 0.5f } });
    CHECK (detector.hearsOtherSound());
    feed ({ -1, 3, 1 }, 12, 20, {});
    CHECK (! detector.hearsOtherSound());
    feed ({ 0, 4, 2 }, 1, 20, {});
    CHECK (! detector.isTested (1) && ! detector.cameBack (0, 2));
}

/** Runs all tests. @return 0 if every check passed, otherwise 1. */
int main()
{
    testRegistry();
    testDetector();

    if (failures == 0)
        std::printf ("All tests passed\n");
    return failures == 0 ? 0 : 1;
}
