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
 * The game's tick (game/world/tick.cpp): turning a player whose connection
 * lags to stone and back, the checks that keep a character's record sane,
 * the rule for players nobody plays any more, and what each tick does to
 * every character: who acts, who sleeps, which bodies go, what is counted.
 */
#include "testutil.h"

#include <string.h>

#include <string>
#include <vector>

#include "core/server.h"
#include "core/helper.h"
#include "app/game.h"
#include "net/connection.h"

#include "fixture.h"
#include "client_player.h"

namespace {

/* a tick with a client that is there and does something, so it is not idle */
void tick_with(ClientPlayer &p, int n = 1)
{
    for (int i = 0; i < n; i++) {
        p.ear.c.lasttick = p.ear.c.lasttick2 = globals()->ticker;
        tick();
    }
}

} // namespace

/* ---- lag ---- */

TEST_CASE("lag: a player whose client is further behind than he allows turns to stone, until it is a second less than "
          "that")
{
    BlankWorld w;
    ClientPlayer me;
    Connection &c = me.ear.c;

    me.c->player.lag_threshold = 100;
    c.rtick = 1000;
    c.ltick = 1000 + 99;
    tick_with(me); /* a hundred ticks behind */
    CHECK(c.ltick == 1100);
    CHECK_FALSE(me.c.has(CF_STONED));
    CHECK(has(logged([&] { tick_with(me); }), "Turned to stone due to lag (5.61s)"));
    CHECK(me.c.has(CF_STONED));

    c.ltick = 1000 + 100 - TICKS - 1;
    tick_with(me);
    CHECK(me.c.has(CF_STONED));
    c.ltick = 1000 + 100 - TICKS - 2;
    CHECK(has(logged([&] { tick_with(me); }), "Unstoned, lag is gone"));
    CHECK_FALSE(me.c.has(CF_STONED));
}

TEST_CASE("lag: without a limit, or driving a monster, nobody turns to stone")
{
    BlankWorld w;
    ClientPlayer me;
    Character npc = make_npc({.name = "Rat", .x = ARENA_X + 3, .y = ARENA_Y});

    me.ear.c.ltick = 5000;
    me.c->player.lag_threshold = 0;
    tick_with(me);
    CHECK_FALSE(me.c.has(CF_STONED));

    npc->player.lag_threshold = 100;
    me.ear.c.usnr = (unsigned)npc.nr();
    npc->connection = me.ear.nr;
    tick_with(me);
    CHECK_FALSE(npc.has(CF_STONED));
    me.ear.c.usnr = (unsigned)me.c.nr();

    me.c->player.lag_threshold = 100;
    tick_with(me);
    CHECK(me.c.has(CF_STONED));
}

TEST_CASE("lag: a player's companion turns to stone and back with him")
{
    BlankWorld w;
    ClientPlayer me;
    Character ghost = make_npc({.name = "Ghost", .x = ARENA_X + 3, .y = ARENA_Y});

    me.c->player.lag_threshold = 100;
    me.c->player.companion = ghost.nr();
    ghost->npc_state.master = me.c.nr();
    me.ear.c.rtick = 0;
    me.ear.c.ltick = 5000;
    tick_with(me);
    CHECK(ghost.has(CF_STONED));
    me.ear.c.ltick = 0;
    tick_with(me);
    CHECK_FALSE(ghost.has(CF_STONED));
}

TEST_CASE("stoning a companion: only an active one that has him as its master, and only a player's")
{
    BlankWorld w;
    Character player = make_player({}), npc = make_npc({.name = "Rat", .x = ARENA_X + 2, .y = ARENA_Y});
    Character ghost = make_npc({.name = "Ghost", .x = ARENA_X + 4, .y = ARENA_Y});
    auto stoned = [&](Character who) {
        ghost->flags &= ~CF_STONED;
        who.stone_companion(1);
        return ghost.has(CF_STONED);
    };

    player->player.companion = npc->player.companion = ghost.nr();
    ghost->npc_state.master = player.nr();
    CHECK(stoned(player));
    player.stone_companion(0);
    CHECK_FALSE(ghost.has(CF_STONED));

    ghost->used = USE_NONACTIVE;
    CHECK_FALSE(stoned(player));
    ghost->used = USE_ACTIVE;
    ghost->npc_state.master = npc.nr();
    CHECK_FALSE(stoned(player));
    CHECK_FALSE(stoned(npc));
    ghost->npc_state.master = player.nr();
    player->player.companion = 0;
    CHECK_FALSE(stoned(player));
}

/* ---- the checks of a character ---- */

TEST_CASE("the checks: a character outside the map's inner part dies")
{
    const struct {
        int x, y;
        bool lives;
    } rows[] = {{1, 1, true},    {MAPX - 2, MAPY - 2, true}, {0, 300, false}, {MAPX - 1, 300, false},
                {300, 0, false}, {300, MAPY - 1, false}};

    for (const auto &r : rows) {
        INFO(r.x, ",", r.y);
        BlankWorld w;
        Character c = make_npc({.name = "Rat"});

        game().map.remove(c);
        c->x = c->tox = (short)r.x;
        c->y = c->toy = (short)r.y;
        Tile::at(r.x, r.y)->ch = (unsigned)c.nr();
        int fine = 0;
        const std::string logs = logged([&] { fine = c.check_sanity(); });
        CHECK((fine != 0) == r.lives);
        CHECK(has(logs, "Killed character Rat (" + num(c) + ") for invalid data") == !r.lives);
        CHECK(c.is_body() == !r.lives);
    }
}

TEST_CASE("the checks: a character missing on its tile is put back, or elsewhere when somebody else stands there")
{
    BlankWorld w;
    Character c = make_npc({.name = "Rat"});
    Tile t = Tile::at(ARENA_X, ARENA_Y);

    int fine = 0;

    CHECK_FALSE(has(logged([&] { fine = c.check_sanity(); }), "Not on map"));
    CHECK(fine == 1);
    t->ch = 0;
    CHECK(has(logged([&] { fine = c.check_sanity(); }), "Not on map (0)!"));
    CHECK(fine == 1);
    CHECK(t->ch == (unsigned)c.nr());

    t->ch = 0;
    Character other = make_player({});
    logged([&] { fine = c.check_sanity(); });
    CHECK(fine == 1);
    CHECK(t->ch == (unsigned)other.nr());
    CHECK(c->x == 900);
    CHECK(c->y == 900);
    CHECK(Tile::at(900, 900)->ch == (unsigned)c.nr());
}

TEST_CASE("the checks: a slot forgets an item that is not its owner's or not in use")
{
    BlankWorld w;
    Character c = make_player({}), other = make_player({.name = "Other", .x = ARENA_X + 3, .y = ARENA_Y});
    struct Place {
        const char *name;
        const char *log;
        std::vector<unsigned *> slots; /* the first and the last */
    };
    struct character &rec = world.chars[c.nr()];
    const Place places[] = {{"backpack", "Reset item", {&rec.item[0], &rec.item[MAXINV - 1]}},
                            {"depot", "Reset depot item", {&rec.depot[0], &rec.depot[MAXDEPOT - 1]}},
                            {"worn", "Reset worn item", {&rec.worn[0], &rec.worn[MAXWORN - 1]}},
                            {"spell", "Reset spell item", {&rec.spell[0], &rec.spell[MAXSPELL - 1]}}};

    for (const Place &p : places) {
        for (unsigned *slot : p.slots) {
            for (int wrong = 0; wrong < 3; wrong++) {
                INFO(p.name, " wrong ", wrong);
                Item it = carry_item(c, Carried::hand);
                c.hand().clear();
                *slot = (unsigned)it.nr();
                if (wrong == 1) {
                    it->carried = (unsigned)other.nr();
                } else if (wrong == 2) {
                    it->used = USE_EMPTY;
                }
                int fine = 0;
                const std::string logs = logged([&] { fine = c.check_sanity(); });
                CHECK(fine == 1);
                CHECK((*slot == 0) == (wrong != 0));
                CHECK(has(logs, p.log) == (wrong != 0));
                *slot = 0;
            }
        }
    }

    c->flags |= CF_BUILDMODE; /* a builder's slots hold markers */
    c->item[3] = 4711;
    c.check_sanity();
    CHECK(c->item[3] == 4711u);
}

TEST_CASE("the checks: a stoned NPC without an active master is freed; with one, and a player, it stays stone")
{
    BlankWorld w;
    Character npc = make_npc({.name = "Rat"}), master = make_player({.x = ARENA_X + 3, .y = ARENA_Y});

    npc->flags |= CF_STONED;
    npc->npc_state.master = master.nr();
    npc.check_sanity();
    CHECK(npc.has(CF_STONED));
    master->used = USE_NONACTIVE;
    CHECK(has(logged([&] { npc.check_sanity(); }), "oops, stoned removed"));
    CHECK_FALSE(npc.has(CF_STONED));
    npc->flags |= CF_STONED;
    npc->npc_state.master = 0;
    npc.check_sanity();
    CHECK_FALSE(npc.has(CF_STONED));

    master->used = USE_ACTIVE;
    master->flags |= CF_STONED;
    master.check_sanity();
    CHECK(master.has(CF_STONED));
}

TEST_CASE("players nobody plays: due after days or weeks by their experience; it is only logged")
{
    BlankWorld w;
    Character c = make_player({.name = "Sleeper"});
    constexpr int DAY = 24 * 60 * 60;
    const struct {
        int points, days;
    } rows[] = {{0, 3},       {1, 7},       {9999, 7},     {10000, 14},   {99999, 14},
                {100000, 28}, {999999, 28}, {1000000, 42}, {50000000, 42}};

    game().clock.set_mode(Clock::Mode::simulated); /* the time stands still */
    for (const auto &r : rows) {
        INFO("experience ", r.points);
        c->points_tot = r.points;
        c->login_date = (int)merc_time() - r.days * DAY;
        CHECK(logged([&] { c.check_expiry(); }).empty());
        c->login_date--;
        CHECK(has(logged([&] { c.check_expiry(); }), "Should have erased player Sleeper"));
    }
    CHECK(c->used == USE_ACTIVE);
}

/* ---- every character's tick ---- */

TEST_CASE("the tick: each character is checked once in 1024 ticks, an inactive one for its age instead")
{
    BlankWorld w;
    Character npc = make_npc({.name = "Rat"}), away = make_player({.name = "Sleeper", .x = ARENA_X + 3, .y = ARENA_Y});
    int fixed_at = 0, aged_at = 0;

    away->used = USE_NONACTIVE;
    away->login_date = 1;
    npc->flags |= CF_NOSLEEP;
    for (int n = 1; n <= 20; n++) {
        globals()->ticker = 5 * 1024 + n - 1;
        npc->item[0] = 4711; /* nobody's */
        const std::string logs = logged([] { tick(); });
        fixed_at += npc->item[0] == 0 ? n : 0;
        aged_at += has(logs, "Should have erased player Sleeper") ? n : 0;
    }
    CHECK(fixed_at == npc.nr());
    CHECK(aged_at == away.nr());
}

TEST_CASE("the tick: a monster's body is gone after half an hour with all it had; a player's stays")
{
    BlankWorld w;
    Character body = make_npc({.name = "Rat"}), player = make_npc({.name = "Ann", .x = ARENA_X + 3, .y = ARENA_Y});
    Item it = carry_item(body, Carried::pack, 0);

    body->flags = CF_BODY;
    player->flags = CF_BODY | CF_PLAYER;
    body->corpse.age = player->corpse.age = minutes(30);
    tick();
    CHECK(body->used == USE_ACTIVE);
    CHECK(body->corpse.age == minutes(30) + 1);
    CHECK(has(logged([] { tick(); }), "removing lost body"));
    CHECK(body->used == USE_EMPTY);
    CHECK(it->used == USE_EMPTY);
    CHECK(player->used == USE_ACTIVE);
    CHECK(player->corpse.age == minutes(30));
}

TEST_CASE("the tick: an NPC acts while it is awake, never sleeps, or is in the middle of a move; a player always")
{
    const struct {
        const char *name;
        bool player;
        int awake, status;
        unsigned long long flags;
        bool acts;
    } rows[] = {{"asleep", false, 0, 1, 0, false},
                {"its last tick awake", false, 1, 1, 0, false},
                {"awake", false, 2, 1, 0, true},
                {"never sleeps", false, 0, 1, CF_NOSLEEP, true},
                {"mid-step", false, 0, 8 + 16, 0, true},
                {"the first frame that is not idle", false, 0, 8, 0, true},
                {"the last idle frame", false, 0, 7, 0, false},
                {"a player", true, 0, 1, 0, true}};

    for (const auto &r : rows) {
        INFO("row: ", r.name);
        BlankWorld w;
        const CharSpec spec = {.name = "Rat", .flags = r.flags};
        Character c = r.player ? make_player(spec) : make_npc(spec);

        c->any.awake = r.awake;
        c->status = (short)r.status;
        tick();
        CHECK(c->any.awake == (r.awake ? r.awake - 1 : 0));
        CHECK(c->current_online_time == r.acts);
        CHECK(c->total_online_time == r.acts);
        CHECK(globals()->total_online_time == r.player);
        CHECK(globals()->awake == r.acts);
    }
}

TEST_CASE("the tick: every 64 ticks the next character in number is woken for a minute")
{
    BlankWorld w;
    Character a = make_npc({.name = "A"}), b = make_npc({.name = "B", .x = ARENA_X + 3, .y = ARENA_Y});

    a->any.awake = b->any.awake = 0;
    globals()->ticker = 6400 - 2;
    tick();
    CHECK(a->any.awake == 0);
    tick();
    CHECK(a->any.awake == minutes(1) - 1); /* less this tick */
    CHECK(b->any.awake == 0);
    globals()->ticker = 6464 - 1;
    tick();
    CHECK(b->any.awake == minutes(1) - 1);
}

TEST_CASE("the tick: values marked as changed are worked out again, for a sleeper too")
{
    BlankWorld w;
    Character c = make_npc({.name = "Rat", .hp = 100});

    c->any.awake = 0;
    c->hp[ST_BARE] = 150;
    c->flags &= ~CF_UPDATE;
    tick();
    CHECK(c->hp[ST_TOTAL] == 100);
    c->flags |= CF_UPDATE;
    tick();
    CHECK(c->hp[ST_TOTAL] == 150);
    CHECK_FALSE(c.has(CF_UPDATE));
}

TEST_CASE("the tick: a player's counts of words said too fast and of bad words run down to nothing")
{
    BlankWorld w;
    Character c = make_player({});

    c->player.say_count = 2;
    c->player.bad_words = 3;
    tick(2);
    CHECK(c->player.say_count == 0);
    CHECK(c->player.bad_words == 1);
    tick(2);
    CHECK(c->player.say_count == 0);
    CHECK(c->player.bad_words == 0);
}

TEST_CASE("the tick: it counts the characters, those who are awake and the players who can be seen")
{
    BlankWorld w;

    make_player({});
    make_player({.name = "Hidden", .flags = CF_INVISIBLE, .x = ARENA_X + 2, .y = ARENA_Y});
    Character away = make_player({.name = "Away", .x = ARENA_X + 4, .y = ARENA_Y});
    Character npc = make_npc({.name = "Rat", .x = ARENA_X + 100, .y = ARENA_Y}); /* he sees none of them */

    away->used = USE_NONACTIVE;
    npc->any.awake = away->any.awake = 0;
    tick();
    CHECK(globals()->character_cnt == 4);
    CHECK(globals()->awake == 2);
    CHECK(globals()->players_online == 1);
}

TEST_CASE("the tick: every connection from the first to the last is served: its messages are read, its view is sent")
{
    for (int slot : {1, MAXPLAYER - 1}) {
        INFO("connection ", slot);
        BlankWorld w;
        ClientPlayer me({}, slot);
        Connection &c = me.ear.c;
        unsigned char buf[ENVELOPE_HEADER + ENVELOPE_MAX];
        const size_t n = envelope_encode(ask_mode(2), CL_PROTO, buf, sizeof(buf));

        REQUIRE(n);
        memcpy(c.inbuf, buf, n);
        c.in_len = (int)n;
        c.ltick = 0;
        std::string logs = logged([&] { tick_with(me); });
        CHECK(c.ltick == 1);
        CHECK(me.c->mode == 2);
        CHECK(c.in_len == 0);
        CHECK_FALSE(messages(me.ear).empty());
        CHECK_FALSE(has(logs, "UNKNOWN ST")); /* one who plays has no login step */

        c.state = LoginState::cap; /* waiting in the queue: his ten seconds are over */
        c.lasttick = globals()->ticker = 5000;
        c.lasttick -= seconds(10);
        c.lasttick2 = 5000;
        messages(me.ear);
        tick();
        CHECK(c.state == LoginState::login);
        CHECK(c.ltick == 1);
        CHECK(messages(me.ear).empty());
    }
}

TEST_CASE("the tick: the most clients ever playing at once is remembered; one still logging in or leaving is no player")
{
    BlankWorld w;
    ClientPlayer a, b({.name = "B", .x = ARENA_X + 3, .y = ARENA_Y}, MAXPLAYER - 2);

    globals()->max_online = 0;
    b.ear.c.lasttick = b.ear.c.lasttick2 = globals()->ticker;
    b.ear.c.state = LoginState::exit;
    b.ear.c.ltick = 0;
    tick_with(a);
    CHECK(globals()->max_online == 1);
    CHECK(b.ear.c.ltick == 1); /* one that is leaving still gets its ticks */
    b.ear.c.state = LoginState::connect;
    b.ear.c.lasttick = globals()->ticker;
    tick_with(a);
    CHECK(globals()->max_online == 1);
    CHECK(b.ear.c.ltick == 1);
    b.ear.c.state = LoginState::normal;
    b.ear.c.lasttick = b.ear.c.lasttick2 = globals()->ticker;
    tick_with(a);
    CHECK(globals()->max_online == 2);
    b.ear.c.state = LoginState::exit;
    tick_with(a);
    CHECK(globals()->max_online == 2);
}

TEST_CASE("the tick: once a second, rain wets the ground of its zone and snow covers it")
{
    BlankWorld w;
    Zone rain, snow;

    rain.id = 3;
    rain.effects = {{ZE_RAIN, 100}};
    snow.id = 4;
    snow.effects = {{ZE_SNOW, 100}};
    game().zones.list = {rain, snow};
    globals()->ticker = 1;
    tick(17);
    CHECK(game().wetness.percent(3) == 0);
    tick(1 + 9 * TICKS);
    CHECK(game().wetness.percent(3) == 10);
    CHECK(game().wetness.percent(4) == 0);
    CHECK(game().snow_cover.percent(4) == 1);
    CHECK(game().snow_cover.percent(3) == 0);
}

TEST_CASE("the tick: the clock goes on, and the message of the day is read again every 4096 ticks")
{
    BlankWorld w;

    globals()->ticker = 4094;
    globals()->uptime = 7;
    write_file("mod.txt", "first");
    game().motd.load();
    write_file("mod.txt", "other");
    tick(2);
    CHECK(globals()->ticker == 4096);
    CHECK(globals()->uptime == 9);
    CHECK(std::string(game().motd.get()) == "first");
    tick();
    CHECK(std::string(game().motd.get()) == "other");
}
