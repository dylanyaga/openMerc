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
 * The game as a whole: the clock and the 18-per-second tick, for both the
 * real server (serve) and the simulation (simulate).
 *
 * Game::step() is one tick: the periodic maintenance, tick() (tick.cpp,
 * the game itself), compressing what each player gets, and the clock moving
 * on. Game::run() is serve's real-time loop around it: pacing, the network
 * (Server, netserver.h), the console, checkpoints and the shutdown. The
 * simulation calls step() itself, with scripted players in between.
 *
 * Game is the root object of the server: there is one (game()), and the
 * game's subsystems are its members (the pathfinder, the item pool, the
 * ban list, the name filter, lab 9's riddles, sight and movement, the map (lights, stepping on tiles), the
 * command and packet counts, the tick counters, the profiler, the message
 * of the day, the pentagram quest, what clients are shown and send, logging in, the
 * connections, the world's population (respawns and the world jobs), and the effects', items' and
 * time-of-day ticks). The world is still the global `world` (world.h).
 */
#ifndef OPENMERC_GAME_H
#define OPENMERC_GAME_H

#include <memory>
#include <time.h>

#include "game/world/path.h"
#include "game/items/item_pool.h"
#include "game/session/ban_list.h"
#include "game/world/recipes.h"
#include "game/world/sprite_table.h"
#include "Common/game_tables.h"
#include "Common/knowledge_data.h"
#include "game/world/area.h"
#include "game/world/zones.h"
#include "game/world/weather.h"
#include "game/session/name_filter.h"
#include "game/npc/lab9.h"
#include "game/world/visibility.h"
#include "game/world/map.h"
#include "game/world/tick_counters.h"
#include "game/items/pentagram_quest.h"
#include "net/packet_stats.h"
#include "app/game_net.h"
#include "app/profiler.h"
#include "game/session/motd.h"
#include "game/session/announcer.h"
#include "game/session/view_sync.h"
#include "game/commands/command_parser.h"
#include "game/session/login_flow.h"
#include "net/netserver.h"
#include "game/world/populator.h"
#include "game/items/item_ticker.h"
#include "game/world/effect_ticker.h"
#include "game/world/global_tick.h"
#include "core/world.h"

/* the game's time: real, or simulated (starts at SIM_EPOCH, moves 1/TICKS s
   per tick, CPU time stands still) so a simulation gives the same results
   everywhere. merc_time() and merc_cpu_centis() read it. */
class Clock {
  public:
    enum class Mode {
        real,
        simulated
    };

    static constexpr time_t SIM_EPOCH = 1767225600; /* 2026-01-01 00:00:00 UTC */

    void set_mode(Mode m)
    {
        mode = m;
        ticks = 0;
    }
    bool simulated(void) const
    {
        return mode == Mode::simulated;
    }
    /* wall clock for the game (dates, expiry, hour of day) */
    time_t now(void) const;
    /* process CPU time in 1/100 s (server load statistics) */
    long cpu_centis(void) const;
    /* one tick has passed */
    void advance(void)
    {
        ticks++;
    }
    /* ticks since set_mode() */
    long long elapsed(void) const
    {
        return ticks;
    }

  private:
    Mode mode = Mode::real;
    long long ticks = 0;
};

struct Quests; /* game/quests/quests.h: include it where they are used */

class Game {
  public:
    Game();
    ~Game();
    Game(const Game &) = delete;
    Game &operator=(const Game &) = delete;

    /* ticks a shutdown keeps running after logging everyone out, so the
	   clients get the message */
    static constexpr int SHUTDOWN_TICKS = 25;

    /* one tick */
    void step(void);

    /* log every connected player out (LO_SHUTDOWN) */
    void log_everyone_out(void);

    /* serve: run in real time until a shutdown has finished */
    void run(void);

    /* the one Game (game()) replaced by a new one, as at the start of the
       process: every subsystem's state is gone (the tests start each case
       from it). Nothing may hold a reference into the old one. */
    static void reset(void);

    /* the game's time: real, or simulated (merc_time(), merc_cpu_centis()) */
    Clock clock;

    /* the world's records (the seven arrays world.db holds); `world`
	   (world.h) names it too, for now */
    World world;

    /* the network: the connections, and in serve the listening socket;
       what it tells the game goes to net_events (before net: it is used
       until net is gone) */
    GameNetEvents net_events;
    Server net{&net_events};

    /* the subsystems */
    Pathfinder pathfinder;
    ItemPool item_pool;
    BanList bans;
    Recipes recipes;
    SpriteTable sprites;
    GameTables tables;   /* treasures, gear, rare weapons, the Labyrinth's parts */
    Knowledge knowledge; /* what the NPCs answer, the riddles and the notes on switches */
    Areas areas;
    const std::unique_ptr<Quests> quests;
    Zones zones;
    Weather weather; /* the weather the zones' climates picked, over the zones' own effects */
    ZoneGround wetness{ZE_RAIN, ZE_WET, 10, 150}; /* how wet each zone's ground is (rain), moved once a second */
    /* how deep the snow lies in each zone: snow 80 piles up in about 20 minutes, melts in about 40 */
    ZoneGround snow_cover{ZE_SNOW, ZE_SNOWCOVER, 1, 40};

    /* moves when what a zone's ground is told as changes: a client is told the zones again */
    unsigned weather_version() const
    {
        return wetness.version() + snow_cover.version() + weather.version();
    }
    /* the strength (percent) of an effect over a zone: what it always has and what the weather lays over it, the
       stronger one */
    int zone_strength(const Zone &z, int kind) const
    {
        const ZoneEffect *e = z.effect(kind);

        return std::max(e ? e->strength : 0, weather.strength(z.id, kind));
    }
    NameFilter names;
    Riddles riddles;
    Visibility visibility;
    Map map;
    PacketStats command_stats{"cl"};
    PacketStats packet_stats{"pkt"};
    Profiler profiler;
    MessageOfTheDay motd;
    TickCounters tick_counters;
    Announcer announcer;
    PentagramQuest pentagrams;
    ViewSync view;
    CommandParser client_commands;
    LoginFlow login;
    Populator populator;
    GlobalTick global_tick;
    EffectTicker effect_ticker;
    ItemTicker item_ticker;

  private:
    /* run(): when the next tick is due, in microseconds (timel()) */
    long long next_tick = 0;
    /* run(): one pass of pacing and network (the old game_loop) */
    void pace(void);

    /* step(): the tick (tick.cpp), its phases in this order */
    void tick(void);
    void tick_clock();
    void tick_send_ticks();        /* each playing client's tick, who is online */
    void tick_read_commands(void); /* the clients' commands, idle checks */
    void tick_logins(void);        /* connections that are logging in */
    void tick_send_changes(void);  /* each playing client's view and values */
    void tick_characters();        /* the characters act, regenerate, expire */
    void tick_world(void);         /* respawns, effects, items, time of day */
};

/* the one Game */
extern Game the_game;
inline Game &game(void)
{
    return the_game;
}
inline World &game_world(void)
{
    return the_game.world;
}
/* the world's globals record (ticker, time of day, flags, ...) */
inline struct global *globals(void)
{
    return the_game.world.globals.data();
}

/* (from the old funcs.h) */
time_t merc_time(void);
long merc_cpu_centis(void);

#endif
