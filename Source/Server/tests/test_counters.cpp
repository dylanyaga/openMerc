/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/*
 * The server's own counts, for gods who look after it: the clients'
 * commands by type (game/world/tick_counters.h), the bytes sent by message
 * type (net/packet_stats.cpp) and the time each task takes
 * (app/profiler.cpp).
 */
#include "testutil.h"

#include <string>
#include <vector>

#include "core/server.h"
#include "app/game.h"
#include "app/profiler.h"
#include "net/packet_stats.h"

#include "command_speaker.h"

TEST_CASE("counts: a type is listed with its share when it came more than a sixteenth as often as the commonest")
{
    CommandStats commands;
    PacketStats bytes;

    for (auto [type, times] : {std::pair{3, 160}, {4, 11}, {5, 10}, {255, 19}}) {
        for (int n = 0; n < times; n++) {
            commands.count((unsigned char)type);
        }
        bytes.count((unsigned char)type, times - 1);
        bytes.count((unsigned char)type, 1);
    }
    const std::string sent = logged([&] { bytes.log(); }), came = logged([&] { commands.log(); });

    CHECK(has(sent, "pkt type  3:   160 (80.00%)"));
    CHECK(has(sent, "pkt type  4:    11 (5.50%)"));
    CHECK_FALSE(has(sent, "pkt type  5:")); /* exactly a sixteenth */
    CHECK(has(sent, "pkt type 255:    19 (9.50%)"));
    CHECK(has(came, "cl type  3:   160 (80.00%)"));
    CHECK(has(came, "cl type  4:    11 (5.50%)"));
    CHECK_FALSE(has(came, "cl type  5:"));
    CHECK(has(came, "cl type 255:    19 (9.50%)"));
}

namespace {

/* the names a god with #prof is shown when the next report comes, with a * before those in the colour of idling */
std::vector<std::string> report(Profiler &p, Speaker &god)
{
    std::vector<std::string> names;

    for (int n = 0; n < TICKS * Profiler::PROF_FREQ - 1; n++) {
        p.tick();
        CHECK(messages(god.ear).empty());
    }
    p.tick();
    for (const merc_Envelope &e : messages(god.ear)) {
        const std::string text = e.body.log.text;
        const size_t end = text.find("  ", text.find_first_not_of(' '));

        names.push_back((e.body.log.font == 3 ? "*" : "") + text.substr(0, end));
    }
    return names;
}

} // namespace

TEST_CASE("the profiler: every two seconds the ten busiest tasks, to who asked for it, and then it counts anew")
{
    BlankWorld w;
    Speaker god({.name = "Zeus", .flags = CF_GOD | CF_PROF}), other({.name = "Bob", .x = ARENA_X + 2}, MAXPLAYER - 2);
    Profiler p;
    /* far longer than a test takes */
    auto busy = [&](int task, int much) {
        p.stop(task, p.start() - (unsigned long long)much * 100000000000000ULL);
    };
    const std::vector<int> tasks = {3, 43, 12, 0, 25, 45, 1, 44, 7, 16, 30, 8};

    for (size_t n = 0; n < tasks.size(); n++) {
        busy(tasks[n], 40 - (int)n);
    }
    busy(100, 50); /* no tasks: not counted */
    busy(-1, 50);
    CHECK(report(p, god) == std::vector<std::string>{"  area_say", "*IDLE", " act", "misc", "tick", " plr_save_char",
                                                     "  pathfinder", "compress", "  update_char", "   can_see", " \n"});
    CHECK(messages(other.ear).empty());

    busy(13, 3);
    busy(42, 4);
    busy(13, 2);
    CHECK(report(p, god) == std::vector<std::string>{" pop_tick", "net IO", " \n"});
    CHECK(report(p, god) == std::vector<std::string>{" \n"});
    busy(13, 1);
    p.clear();
    CHECK(report(p, god) == std::vector<std::string>{" \n"});
}
