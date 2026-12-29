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
 * What characters do with their hands and feet (game/characters/act.cpp,
 * game/actions/action.cpp): starting a step, a turn or a misc action (attack,
 * pick up, drop, give, use, bow, wave, a skill), what each does when its last
 * frame is over, what an order does until it ends, stepping onto and off
 * things (game/world/map.cpp), and the pace of it all. The animation frames
 * are in test_motions.cpp, walking there and turning in test_npc_rules.cpp.
 */
#include "testutil.h"

#include <stdlib.h>
#include <string.h>

#include <functional>
#include <string>
#include <vector>

#include "core/server.h"
#include "core/helper.h"
#include "Common/itemdrivers.h"
#include "core/numbers.h"
#include "app/game.h"
#include "app/profiler.h"
#include "game/actions/action.h"
#include "game/items/item_data.h"
#include "game/npc/driver.h"

#include "fixture.h"
#include "world_rules.h"
#include "client_player.h"

namespace {

/* the four straight facings: the tile in front, and the misc animation's first frame */
struct Facing {
    int dir, dx, dy, frame;
};
const Facing straight[] = {{DX_UP, 0, -1, 160}, {DX_DOWN, 0, 1, 168}, {DX_LEFT, -1, 0, 176}, {DX_RIGHT, 1, 0, 184}};
const int diagonal[] = {DX_LEFTUP, DX_LEFTDOWN, DX_RIGHTUP, DX_RIGHTDOWN};

void finish(Character c, int code)
{
    c->cerrno = ERR_NONE;
    action_by_code(code)->finish(c);
}

/* the character by hand at a spot no character reaches (the map's outermost tiles), or back */
void put(Character c, int x, int y)
{
    c->x = c->tox = (short)x;
    c->y = c->toy = (short)y;
}

/* an item of the test's own put on a tile by hand, wherever it is */
Item lay(int x, int y, const ItemSpec &spec = {})
{
    define_item_template(FIXTURE_ITEM_TEMPLATE, spec);
    Item it = Item::create(FIXTURE_ITEM_TEMPLATE);

    REQUIRE(it);
    it->x = (short)x;
    it->y = (short)y;
    Tile::at(x, y)->it = (unsigned)it.nr();
    return it;
}

unsigned on_tile(int x, int y)
{
    return Tile::at(x, y)->it;
}

int light_at(int x, int y)
{
    return Tile::at(x, y)->light;
}

/* a player and the tile before him, which he faces */
struct Doer {
    BlankWorld w;
    ClientPlayer me{{.name = "Ann"}};
    Character c = me.c;
    static constexpr int fx = ARENA_X + 1, fy = ARENA_Y;

    Doer()
    {
        c->dir = DX_RIGHT;
        c->skill[SK_PERCEPT][ST_BARE] = 100; /* he sees far */
        c.recompute();
    }
    /* the action is over; what he is told */
    std::string does(int code)
    {
        finish(c, code);
        return all_told(me.ear);
    }
};

} // namespace

/* ---- starting ---- */

TEST_CASE("entering a tile: not one with somebody on it or coming to it, a wall, or an item that blocks")
{
    BlankWorld w;
    Tile t = Tile::at(ARENA_X, ARENA_Y);

    CHECK(t.can_enter());
    t->ch = 5;
    CHECK_FALSE(t.can_enter());
    t->ch = 0;
    t->to_ch = 5;
    CHECK_FALSE(t.can_enter());
    t->to_ch = 0;
    t->flags |= MF_MOVEBLOCK;
    CHECK_FALSE(t.can_enter());
    t->flags = 0;
    Item it = lay(ARENA_X, ARENA_Y);
    CHECK(t.can_enter());
    it->flags |= IF_MOVEBLOCK;
    CHECK_FALSE(t.can_enter());
}

TEST_CASE("stepping: the next tile is reserved; it takes facing that way, a free tile, and beside a diagonal two more")
{
    BlankWorld w;
    Character c = make_player({});
    const struct {
        int dir, dx, dy, frame;
    } ways[] = {{DX_UP, 0, -1, 16},      {DX_DOWN, 0, 1, 24},      {DX_LEFT, -1, 0, 32},    {DX_RIGHT, 1, 0, 40},
                {DX_LEFTUP, -1, -1, 48}, {DX_LEFTDOWN, -1, 1, 60}, {DX_RIGHTUP, 1, -1, 72}, {DX_RIGHTDOWN, 1, 1, 84}};
    int dir = 0;
    Tile next;
    /* he sets out; true: the step has begun */
    auto steps = [&](const auto &way) {
        c->status = 0;
        put(c, ARENA_X, ARENA_Y);
        next = Tile::at(ARENA_X + way.dx, ARENA_Y + way.dy);
        c.act_move(dir);
        const bool begun = c->status == way.frame && next->to_ch == (unsigned)c.nr();
        const bool stands = c->status == 0 && next->to_ch != (unsigned)c.nr() && c->tox == ARENA_X && c->toy == ARENA_Y;
        CHECK(begun != stands);
        CHECK(c->cerrno == (begun ? ERR_NONE : ERR_FAILED));
        if (begun) {
            CHECK(c->tox == ARENA_X + way.dx);
            CHECK(c->toy == ARENA_Y + way.dy);
            next->to_ch = 0;
        }
        return begun;
    };

    for (const auto &way : ways) {
        INFO("direction ", way.dir);
        dir = way.dir;
        c->dir = (unsigned char)(way.dir % 8 + 1);
        CHECK_FALSE(steps(way));
        c->dir = (unsigned char)way.dir;
        CHECK(steps(way));

        /* a wall on any tile round him stops the ways that need it */
        for (int dy = -1; dy <= 1; dy++) {
            for (int dx = -1; dx <= 1; dx++) {
                if (!dx && !dy) {
                    continue;
                }
                INFO("wall at ", dx, ",", dy);
                const bool ahead = dx == way.dx && dy == way.dy;
                const bool beside = way.dx && way.dy && ((dx == way.dx && !dy) || (!dx && dy == way.dy));
                Tile::at(ARENA_X + dx, ARENA_Y + dy)->flags |= MF_MOVEBLOCK;
                const bool in_the_way = ahead || beside;
                CHECK(steps(way) != in_the_way);
                Tile::at(ARENA_X + dx, ARENA_Y + dy)->flags = 0;
            }
        }
    }
}

TEST_CASE("stepping: no direction, and no step off the map or onto its last row or column")
{
    BlankWorld w;
    Character c = make_player({});
    const struct {
        int x, y, dir;
        bool goes;
    } rows[] = {
            {1, 500, DX_LEFT, true},
            {0, 500, DX_LEFT, false},
            {500, 1, DX_UP, true},
            {500, 0, DX_UP, false},
            {MAPX - 3, 500, DX_RIGHT, true},
            {MAPX - 2, 500, DX_RIGHT, false},
            {500, MAPY - 3, DX_DOWN, true},
            {500, MAPY - 2, DX_DOWN, false},
            {0, 500, DX_UP, true},
            {MAPX - 2, 500, DX_UP, true},
            {500, 0, DX_LEFT, true},
            {500, MAPY - 2, DX_LEFT, true},
            {0, 500, DX_LEFTUP, false},
            {500, 0, DX_RIGHTUP, false},
            {MAPX - 2, 500, DX_RIGHTDOWN, false},
            {500, MAPY - 2, DX_LEFTDOWN, false},
            {500, 500, 0, false},
            {500, 500, 9, false},
    };

    for (const auto &r : rows) {
        INFO("from ", r.x, ",", r.y, " direction ", r.dir);
        put(c, r.x, r.y);
        c->dir = (unsigned char)r.dir;
        c->status = 0;
        c.act_move(r.dir);
        CHECK((c->status != 0) == r.goes);
        CHECK(c->cerrno == (r.goes ? ERR_NONE : ERR_FAILED));
        if (r.goes) {
            Tile::at(c->tox, c->toy)->to_ch = 0;
        }
    }
}

TEST_CASE("stepping: not while someone he fights holds him")
{
    BlankWorld w;
    Character c = make_player({});
    Character foe = make_npc({.name = "Foe", .x = ARENA_X + 3, .y = ARENA_Y});

    c->dir = DX_RIGHT;
    c->status = 0;
    c->enemy[0] = (unsigned short)foe.nr();
    foe->attack_cn = foe->current_enemy = (unsigned short)c.nr();
    c->escape_timer = 10;
    c.act_move(DX_RIGHT);
    CHECK(c->cerrno == ERR_FAILED);
    CHECK(c->status == 0);
    CHECK(Tile::at(ARENA_X + 1, ARENA_Y)->to_ch == 0);
    foe->attack_cn = 0;
    c.act_move(DX_RIGHT);
    CHECK(c->cerrno == ERR_NONE);
    CHECK(c->status == 40);
}

namespace {

/* a misc action: how it is started, and whether it is refused to a simple character and to one who is held in a fight */
struct Start {
    const char *name;
    int code;
    void (Character::*act)() const;
    bool simple_may, held_may, at_the_edge;
};
const Start starts[] = {{"pick up", ACT_PICKUP, &Character::act_pickup, false, false, false},
                        {"drop", ACT_DROP, &Character::act_drop, false, false, false},
                        {"use", ACT_USE, &Character::act_use, false, false, false},
                        {"give", ACT_GIVE, &Character::act_give, false, true, false},
                        {"bow", ACT_BOW, &Character::act_bow, false, true, false},
                        {"wave", ACT_WAVE, &Character::act_wave, false, true, false},
                        {"skill", ACT_SKILL, &Character::act_skill, false, true, true},
                        {"attack", ACT_ATTACK, &Character::act_attack, true, true, false}};

/* c starts the action; true: its animation runs, false: nothing has changed and it failed */
bool begins(Character c, const Start &s, int frame)
{
    c->status = 0;
    c->status2 = 77;
    c->cerrno = 55;
    (c.*s.act)();
    const bool attack = c->status2 == ACT_ATTACK || c->status2 == ACT_ATTACK_SURROUND || c->status2 == ACT_ATTACK_OTHER;
    const bool begun = c->status == frame && (s.code == ACT_ATTACK ? attack : c->status2 == s.code);
    const bool refused = c->status == 0 && c->status2 == 77;

    CHECK(begun != refused);
    CHECK(c->cerrno == (begun ? ERR_NONE : ERR_FAILED));
    return begun;
}

} // namespace

TEST_CASE("starting an action: it plays towards the tile in front, and only facing straight")
{
    BlankWorld w;
    Character c = make_player({});

    for (const Start &s : starts) {
        INFO("row: ", s.name);
        for (const Facing &f : straight) {
            INFO("facing ", f.dir);
            c->dir = (unsigned char)f.dir;
            CHECK(begins(c, s, f.frame));
        }
        for (int dir : diagonal) {
            INFO("facing ", dir);
            c->dir = (unsigned char)dir;
            CHECK_FALSE(begins(c, s, 0));
        }
        c->dir = 0;
        CHECK_FALSE(begins(c, s, 0));
    }
}

TEST_CASE("starting an action: not towards the outside of the map; a skill needs no tile in front")
{
    BlankWorld w;
    Character c = make_player({});

    for (const Start &s : starts) {
        INFO("row: ", s.name);
        for (const Facing &f : straight) {
            INFO("facing ", f.dir);
            c->dir = (unsigned char)f.dir;
            put(c,
                f.dir == DX_LEFT    ? 0
                : f.dir == DX_RIGHT ? MAPX - 1
                                    : 500,
                f.dir == DX_UP     ? 0
                : f.dir == DX_DOWN ? MAPY - 1
                                   : 500);
            CHECK(begins(c, s, f.frame) == s.at_the_edge);
            put(c, f.dir == DX_LEFT ? 1 : 500, f.dir == DX_UP ? 1 : MAPY - 2);
            CHECK(begins(c, s, f.frame));
        }
    }
}

TEST_CASE("starting an action: a simple character only attacks; one held in a fight does not pick up, drop or use")
{
    BlankWorld w;
    Character c = make_player({});
    Character foe = make_npc({.name = "Foe", .x = ARENA_X + 3, .y = ARENA_Y});

    c->dir = DX_RIGHT;
    for (const Start &s : starts) {
        INFO("row: ", s.name);
        c->flags |= CF_SIMPLE;
        CHECK(begins(c, s, 184) == s.simple_may);
        c->flags &= ~CF_SIMPLE;

        c->enemy[0] = (unsigned short)foe.nr();
        foe->attack_cn = foe->current_enemy = (unsigned short)c.nr();
        c->escape_timer = 10;
        CHECK(begins(c, s, 184) == s.held_may);
        c->enemy[0] = 0;
        CHECK(begins(c, s, 184));
    }
}

TEST_CASE("attacking: one of three moves, never the same twice running; a simple character knows only the first")
{
    BlankWorld w;
    Character c = make_player({});
    int seen[3] = {}, last = -1;

    c->dir = DX_RIGHT;
    for (int n = 0; n < 60; n++) {
        c.act_attack();
        const int move = c->status2 == ACT_ATTACK ? 0 : c->status2 == ACT_ATTACK_SURROUND ? 1 : 2;
        const bool known = move != 2 || c->status2 == ACT_ATTACK_OTHER;
        CHECK(known);
        CHECK(move != last);
        CHECK(c->lastattack == move);
        seen[move]++;
        last = move;
    }
    CHECK(seen[0] > 0);
    CHECK(seen[1] > 0);
    CHECK(seen[2] > 0);

    c->flags |= CF_SIMPLE;
    for (int n = 0; n < 5; n++) {
        c.act_attack();
        CHECK(c->status2 == ACT_ATTACK);
    }
}

TEST_CASE("turning: nothing to do when he faces that way, a failure for no direction, else the turn begins")
{
    BlankWorld w;
    Character c = make_player({});

    c->dir = DX_UP;
    c->status = 0;
    c.act_turn(DX_UP);
    CHECK(c->cerrno == ERR_SUCCESS);
    CHECK(c->status == 0);
    for (int dir : {0, 9, -1}) {
        INFO("direction ", dir);
        const std::string logs = logged([&] { c.act_turn(dir); });
        CHECK(has(logs, "unknown dir " + std::to_string(dir)));
        CHECK(c->cerrno == ERR_FAILED);
        CHECK(c->status == 0);
    }
    for (int dir : {DX_RIGHT, DX_RIGHTDOWN}) {
        c->status = 0;
        c.act_turn(dir);
        CHECK(c->cerrno == ERR_NONE);
        CHECK(c->status != 0);
    }
}

TEST_CASE("standing: the idle frame shows the facing; a facing that is none is logged and becomes up")
{
    BlankWorld w;
    Character c = make_player({});
    const int frames[] = {/* right */ 3, /* left */ 2, /* up */ 0, /* down */ 1, 4, 5, 6, 7};

    for (int dir = DX_RIGHT; dir <= DX_RIGHTDOWN; dir++) {
        INFO("facing ", dir);
        c->dir = (unsigned char)dir;
        c->status = 99;
        c.reset_status();
        CHECK(c->status == frames[dir - 1]);
    }
    for (int dir : {0, 9}) {
        c->dir = (unsigned char)dir;
        c->status = 99;
        CHECK(has(logged([&] { c.reset_status(); }), "illegal value for dir: " + std::to_string(dir)));
        CHECK(c->dir == DX_UP);
        CHECK(c->status == 0);
    }
}

TEST_CASE("wearing: whether an item of a template is worn, in any place")
{
    BlankWorld w;
    Character c = make_player({});

    CHECK_FALSE(c.wears(FIXTURE_ITEM_TEMPLATE));
    carry_item(c, Carried::pack, 0);
    CHECK_FALSE(c.wears(FIXTURE_ITEM_TEMPLATE));
    for (int slot : {0, MAXWORN - 1}) {
        carry_item(c, Carried::worn, slot);
        CHECK(c.wears(FIXTURE_ITEM_TEMPLATE));
        CHECK_FALSE(c.wears(FIXTURE_ITEM_TEMPLATE - 1));
        c->worn[slot] = 0;
    }
}

/* ---- finishing ---- */

TEST_CASE("the blow: it falls on whom he attacks, on the tile in front, coming to it or just gone from it")
{
    const struct {
        const char *name;
        bool ch, to_ch, left;
    } rows[] = {{"there", true, false, false}, {"arriving", false, true, false}, {"just gone", false, false, true}};

    for (const Facing &f : straight) {
        for (const auto &r : rows) {
            INFO("facing ", f.dir, ", the foe is ", r.name);
            Doer t;
            Character foe = make_npc({.name = "Foe", .x = ARENA_X + 5, .y = ARENA_Y + 5});
            Tile front = Tile::at(ARENA_X + f.dx, ARENA_Y + f.dy);

            t.c->dir = (unsigned char)f.dir;
            t.c->attack_cn = (unsigned short)foe.nr();
            CHECK(t.does(ACT_ATTACK) == "Your target moved away!\n");
            CHECK(foe->enemy[0] == 0);

            front->ch = r.ch ? (unsigned)foe.nr() : 0;
            front->to_ch = r.to_ch ? (unsigned)foe.nr() : 0;
            if (r.left) { /* gone from another tile of the same row or column is not enough */
                foe->frx = (short)(ARENA_X + f.dx);
                foe->fry = (short)(ARENA_Y + f.dy + 1);
                CHECK(has(t.does(ACT_ATTACK), "moved away"));
                foe->frx++;
                foe->fry--;
                CHECK(has(t.does(ACT_ATTACK), "moved away"));
            }
            foe->frx = (short)(r.left ? ARENA_X + f.dx : 0);
            foe->fry = (short)(r.left ? ARENA_Y + f.dy : 0);
            CHECK_FALSE(has(t.does(ACT_ATTACK), "moved away"));
            CHECK(foe->enemy[0] == t.c.nr()); /* he was struck at */
        }
    }
}

TEST_CASE("facing: he faces who is on the tile before him, and has his back to who is on the one behind; askew nobody")
{
    BlankWorld w;
    Character c = make_player({});
    Character other = make_npc({.name = "Other", .x = ARENA_X + 5, .y = ARENA_Y});

    for (int dir = DX_RIGHT; dir <= DX_RIGHTDOWN; dir++) {
        c->dir = (unsigned char)dir;
        for (int dy = -1; dy <= 1; dy++) {
            for (int dx = -1; dx <= 1; dx++) {
                INFO("facing ", dir, ", the other at ", dx, ",", dy);
                bool front = false, back = false;
                for (const Facing &f : straight) {
                    front = front || (f.dir == dir && f.dx == dx && f.dy == dy);
                    back = back || (f.dir == dir && f.dx == -dx && f.dy == -dy);
                }
                other->x = (short)(c->x + dx);
                other->y = (short)(c->y + dy);
                CHECK((c.is_facing(other) != 0) == front);
                CHECK((c.is_back(other) != 0) == back);
            }
        }
    }
}

TEST_CASE("the blow: somebody else in front is not struck, and facing askew it is logged as a mistake")
{
    Doer t;
    Character foe = make_npc({.name = "Foe", .x = ARENA_X + 5, .y = ARENA_Y});
    Character other = make_npc({.name = "Other", .x = Doer::fx, .y = Doer::fy});

    t.c->attack_cn = (unsigned short)foe.nr();
    CHECK(t.does(ACT_ATTACK).empty());
    CHECK(other->enemy[0] == 0);

    t.c->attack_cn = (unsigned short)other.nr();
    t.c->dir = DX_RIGHTUP;
    CHECK(has(logged([&] { t.does(ACT_ATTACK); }), "unknown dir 7"));
    CHECK(t.c->cerrno == ERR_FAILED);
    CHECK(other->enemy[0] == 0);
    t.c->dir = DX_RIGHT;
    t.does(ACT_ATTACK);
    CHECK(other->enemy[0] == t.c.nr());
}

TEST_CASE("the blow: only the sweeping move also strikes those beside him")
{
    for (int code : {ACT_ATTACK, ACT_ATTACK_SURROUND, ACT_ATTACK_OTHER}) {
        INFO("move ", code);
        Doer t;
        Character foe = make_npc({.name = "Foe", .hp = 900, .x = Doer::fx, .y = Doer::fy});
        Character beside = make_npc({.name = "Beside", .hp = 900, .x = ARENA_X, .y = ARENA_Y + 1});

        t.c->weapon = 20;
        t.c->skill[SK_SURROUND][ST_BARE] = 1;
        t.c->skill[SK_SURROUND][ST_TOTAL] = 200;
        t.c->attack_cn = (unsigned short)foe.nr();
        beside->attack_cn = (unsigned short)t.c.nr();
        next_roll(0); /* a hit */
        t.does(code);
        CHECK(foe->a_hp < 900 * 1000);
        CHECK((beside->a_hp < 900 * 1000) == (code == ACT_ATTACK_SURROUND));
    }
}

TEST_CASE("the blow: one that does no damage sounds different from one that does, to the one it hits too")
{
    for (bool armoured : {false, true}) {
        INFO("armoured ", armoured);
        Doer t;
        ClientPlayer foe({.name = "Foe", .x = Doer::fx, .y = Doer::fy}, MAXPLAYER - 2);

        t.c->flags |= CF_GOD; /* may attack a player */
        t.c->sound = 100;
        t.c->weapon = 5;
        foe.c->armor = armoured ? 500 : 0;
        t.c->attack_cn = (unsigned short)foe.c.nr();
        next_roll(5); /* a hit */
        finish(t.c, ACT_ATTACK);
        CHECK((foe.c->a_hp < 100 * 1000) == !armoured);
        for (Listener *ear : {&t.me.ear, &foe.ear}) {
            std::vector<int> sounds;
            for (const merc_Envelope &e : messages(*ear)) {
                if (e.which_body == merc_Envelope_play_sound_tag) {
                    sounds.push_back(e.body.play_sound.sample);
                }
            }
            CHECK(sounds == std::vector<int>{100 + (armoured ? SND_HIT_NO_DAMAGE : SND_HIT)});
        }
    }
}

TEST_CASE("picking up: the item in front goes into the first free slot of the backpack")
{
    for (const Facing &f : straight) {
        INFO("facing ", f.dir);
        Doer t;
        const int x = ARENA_X + f.dx, y = ARENA_Y + f.dy;
        Item it = lay(x, y);

        carry_item(t.c, Carried::pack, 0);
        t.c->dir = (unsigned char)f.dir;
        t.c->flags &= ~CF_UPDATE;
        const std::string logs = logged([&] { t.does(ACT_PICKUP); });
        CHECK(has(logs, "Took thing"));
        CHECK(t.c->cerrno == ERR_SUCCESS);
        CHECK(t.c.has(CF_UPDATE));
        CHECK(t.c->item[1] == (unsigned)it.nr());
        CHECK(it->carried == (unsigned)t.c.nr());
        CHECK(it->x == 0);
        CHECK(it->y == 0);
        CHECK(on_tile(x, y) == 0);
        CHECK(t.c.hand().empty());
    }
}

TEST_CASE("picking up: with a full backpack the item stays in a player's hand; an NPC always takes it in the hand")
{
    Doer t;

    for (int slot = 0; slot < MAXINV; slot++) {
        carry_item(t.c, Carried::pack, slot);
    }
    Item it = lay(Doer::fx, Doer::fy);
    t.does(ACT_PICKUP);
    CHECK(t.c.hand().holds(it));

    t.c.hand().clear();
    t.c->item[MAXINV - 1] = 0; /* room in the last slot */
    Item second = lay(Doer::fx, Doer::fy);
    t.does(ACT_PICKUP);
    CHECK(t.c->item[MAXINV - 1] == (unsigned)second.nr());
    CHECK(t.c.hand().empty());

    Character npc = make_npc({.name = "Rat", .x = ARENA_X, .y = ARENA_Y + 3});
    npc->dir = DX_RIGHT;
    Item third = lay(ARENA_X + 1, ARENA_Y + 3);
    finish(npc, ACT_PICKUP);
    CHECK(npc.hand().holds(third));
    CHECK(npc->item[0] == 0);
    CHECK(third->carried == (unsigned)npc.nr());
}

TEST_CASE("picking up: money goes into the purse and is gone")
{
    Doer t;
    Item it = lay(Doer::fx, Doer::fy, {.flags = IF_TAKE | IF_MONEY, .value = 1234});

    t.c->gold = 100;
    CHECK(t.does(ACT_PICKUP) == "You got 12G 34S\n");
    CHECK(t.c->gold == 1334);
    CHECK(t.c->cerrno == ERR_SUCCESS);
    CHECK(it->used == USE_EMPTY);
    CHECK(on_tile(Doer::fx, Doer::fy) == 0);
    CHECK(t.c->item[0] == 0);
}

TEST_CASE("picking up: nothing in front, something fixed, a hand that is full or facing askew fail")
{
    Doer t;
    auto fails = [&] {
        t.does(ACT_PICKUP);
        return t.c->cerrno == ERR_FAILED && t.c->item[0] == 0;
    };

    CHECK(fails());
    Item it = lay(Doer::fx, Doer::fy, {.flags = IF_LOOK});
    CHECK(fails());
    CHECK(on_tile(Doer::fx, Doer::fy) == (unsigned)it.nr());
    it->flags |= IF_TAKE;
    t.c.hand().hold_money(5);
    CHECK(fails());
    t.c.hand().clear();
    t.c->dir = DX_RIGHTUP;
    CHECK(fails());
    t.c->dir = DX_RIGHT;
    CHECK_FALSE(fails());
}

TEST_CASE("picking up, dropping, using: what lies beyond the map's edge is no tile, though its number is another's")
{
    Doer t;
    /* one step further left or right, the tile numbers go on in the row above or below */
    Item left = lay(MAPX - 1, 499, {.flags = IF_TAKE | IF_USE | IF_USEACTIVATE});
    Item right = lay(0, 501, {.flags = IF_TAKE | IF_USE | IF_USEACTIVATE});
    const struct {
        int x, y, dir;
    } rows[] = {{0, 500, DX_LEFT}, {MAPX - 1, 500, DX_RIGHT}, {500, 0, DX_UP}, {500, MAPY - 1, DX_DOWN}};

    left->duration = right->duration = 9;
    for (const auto &r : rows) {
        INFO("at ", r.x, ",", r.y);
        put(t.c, r.x, r.y);
        t.c->dir = (unsigned char)r.dir;
        for (int code : {ACT_PICKUP, ACT_USE, ACT_DROP}) {
            INFO("action ", code);
            Item held;
            if (code == ACT_DROP) {
                left->flags = right->flags = IF_STEPACTION; /* a drop there would step on them */
                held = carry_item(t.c, Carried::hand);
            }
            t.does(code);
            CHECK(t.c->cerrno == ERR_FAILED);
            CHECK(t.c.hand().empty() == (code != ACT_DROP));
            t.c.hand().clear();
            left->flags = right->flags = IF_TAKE | IF_USE | IF_USEACTIVATE;
        }
        CHECK(on_tile(MAPX - 1, 499) == (unsigned)left.nr());
        CHECK(on_tile(0, 501) == (unsigned)right.nr());
        CHECK(left->active == 0);
        CHECK(right->active == 0);
    }
}

TEST_CASE("picking up, using, dropping: one tile inside the map's edge the outermost tile is still within reach")
{
    const struct {
        int x, y, dir, fx, fy;
    } rows[] = {{1, 500, DX_LEFT, 0, 500},
                {MAPX - 2, 500, DX_RIGHT, MAPX - 1, 500},
                {500, 1, DX_UP, 500, 0},
                {500, MAPY - 2, DX_DOWN, 500, MAPY - 1}};

    for (const auto &r : rows) {
        INFO("at ", r.x, ",", r.y);
        Doer t;
        Item it = lay(r.fx, r.fy, {.flags = IF_USE | IF_USEACTIVATE});

        it->duration = 9;
        put(t.c, r.x, r.y);
        t.c->dir = (unsigned char)r.dir;
        t.does(ACT_USE);
        CHECK(it->active == 9);
        it->flags |= IF_TAKE;
        t.does(ACT_PICKUP);
        CHECK(it->carried == (unsigned)t.c.nr());
        t.c.hand().hold(it);
        t.does(ACT_DROP);
        CHECK(on_tile(r.fx, r.fy) == (unsigned)it.nr());
    }
}

/* the light of every tile round the arena's middle */
static std::vector<int> lights_around()
{
    std::vector<int> v;

    for (int y = ARENA_Y - 15; y <= ARENA_Y + 15; y++) {
        for (int x = ARENA_X - 15; x <= ARENA_X + 15; x++) {
            v.push_back(light_at(x, y));
        }
    }
    return v;
}

TEST_CASE("the light of what is picked up or dropped goes with it: the light it gives as it is, lit or not")
{
    for (const Facing &f : straight) {
        for (int active : {0, 1}) {
            for (bool money : {false, true}) {
                INFO("facing ", f.dir, " active ", active, " money ", money);
                Doer t;
                const int x = ARENA_X + f.dx, y = ARENA_Y + f.dy, dark = light_at(x, y);
                const std::vector<int> all_dark = lights_around();
                auto give_light = [&](Item it) {
                    it->active = (unsigned)active;
                    it->light[active] = 60;
                    it->light[!active] = 7;
                };

                t.c->dir = (unsigned char)f.dir;
                if (!money) {
                    give_light(carry_item(t.c, Carried::hand));
                    t.does(ACT_DROP);
                    REQUIRE(t.c->cerrno == ERR_SUCCESS);
                } else {
                    give_light(lay(x, y, {.flags = IF_TAKE | IF_MONEY, .value = 1}));
                    game().map.add_light(x, y, 60);
                }
                CHECK(light_at(x, y) == dark + 60);
                t.does(ACT_PICKUP);
                CHECK(lights_around() == all_dark);
            }
        }
    }
}

TEST_CASE("dropping: what is in the hand lies on the tile in front")
{
    for (const Facing &f : straight) {
        INFO("facing ", f.dir);
        Doer t;
        const int x = ARENA_X + f.dx, y = ARENA_Y + f.dy;
        Item it = carry_item(t.c, Carried::hand);

        t.c->dir = (unsigned char)f.dir;
        t.c->flags &= ~CF_UPDATE;
        const std::string logs = logged([&] { t.does(ACT_DROP); });
        CHECK(has(logs, "Dropped thing"));
        CHECK(t.c->cerrno == ERR_SUCCESS);
        CHECK(t.c.has(CF_UPDATE));
        CHECK(t.c.hand().empty());
        CHECK(on_tile(x, y) == (unsigned)it.nr());
        CHECK(it->x == x);
        CHECK(it->y == y);
        CHECK(it->carried == 0);
    }
}

TEST_CASE("dropping: not onto somebody, somebody's next tile, an item or a wall, nor facing askew; an empty hand does "
          "nothing")
{
    Doer t;
    Tile front = Tile::at(Doer::fx, Doer::fy);

    t.does(ACT_DROP);
    CHECK(t.c->cerrno == ERR_NONE);
    Item held = carry_item(t.c, Carried::hand);
    auto fails = [&] {
        t.does(ACT_DROP);
        return t.c->cerrno == ERR_FAILED && t.c.hand().holds(held);
    };

    front->ch = 5;
    CHECK(fails());
    front->ch = 0;
    front->to_ch = 5;
    CHECK(fails());
    front->to_ch = 0;
    Item there = lay(Doer::fx, Doer::fy);
    CHECK(fails());
    CHECK(front->it == (unsigned)there.nr());
    front->it = 0;
    front->flags = MF_MOVEBLOCK;
    CHECK(fails());
    front->flags = 0;
    t.c->dir = DX_RIGHTUP;
    CHECK(fails());
    t.c->dir = DX_RIGHT;
    CHECK_FALSE(fails());
}

TEST_CASE("a table: one thing at a time can be put on it, seen, used and taken, though nobody walks there")
{
    Doer t;
    Tile front = Tile::at(Doer::fx, Doer::fy);

    front->fsprite = 1242;
    front->flags = MF_MOVEBLOCK | MF_SURFACE;
    front->item_y = -20;
    Item cup = carry_item(t.c, Carried::hand);
    t.does(ACT_DROP);
    CHECK(t.c->cerrno == ERR_SUCCESS);
    CHECK(front->it == (unsigned)cup.nr());
    CHECK(front->item_y == -20);

    Item second = carry_item(t.c, Carried::hand);
    t.does(ACT_DROP);
    CHECK(t.c->cerrno == ERR_FAILED);
    CHECK(t.c.hand().holds(second));
    t.c.hand().clear();

    t.does(ACT_PICKUP);
    CHECK(t.c->cerrno == ERR_SUCCESS);
    CHECK(cup->carried == t.c.nr());
    CHECK(front->it == 0);
    CHECK(front->item_y == -20); /* the table's height, not the cup's */
    CHECK(front->fsprite == 1242);
    CHECK_FALSE(cup.drop_at(Doer::fx, Doer::fy)); /* what the game scatters by itself does not land there */
}

TEST_CASE("dropping: onto a trap or a fire he steps on it instead and keeps what he holds")
{
    Doer t;
    define_item_template(IT_BLANK, {.name = "blank"}); /* the fire's spell */
    Item fire = lay(Doer::fx, Doer::fy, {.flags = IF_STEPACTION, .driver = IDR_CAMPFIRE});
    Item held = carry_item(t.c, Carried::hand);

    CHECK(has(t.does(ACT_DROP), "Outch!"));
    CHECK(t.c->cerrno == ERR_FAILED);
    CHECK(t.c.hand().holds(held));
    CHECK(on_tile(Doer::fx, Doer::fy) == (unsigned)fire.nr());
}

TEST_CASE("dropping: a lag scroll may not be dropped")
{
    Doer t;
    Item scroll = carry_item(t.c, Carried::hand);

    scroll->temp = IT_LAGSCROLL;
    CHECK(t.does(ACT_DROP) == "You are not allowed to do that!\n");
    CHECK(t.c->cerrno == ERR_FAILED);
    CHECK(t.c.hand().holds(scroll));
    CHECK(on_tile(Doer::fx, Doer::fy) == 0);
}

TEST_CASE("dropping money: a heap that shows about how much it is, and can be taken again")
{
    Doer t;
    const struct {
        int silver;
        Picture picture;
        const char *text;
    } rows[] = {
            {1, Picture::silver_1, "A lonely silver coin"},
            {2, Picture::silver_1, "A couple of silver coins"},
            {3, Picture::silver_1, "A few silver coins"},
            {9, Picture::silver_1, "A few silver coins"},
            {10, Picture::silver_10, "A pile of silver coins"},
            {99, Picture::silver_10, "A pile of silver coins"},
            {100, Picture::gold_1, "Some gold coins"},
            {999, Picture::gold_1, "Some gold coins"},
            {1000, Picture::gold_10, "A small pile of gold coins"},
            {9999, Picture::gold_10, "A small pile of gold coins"},
            {10000, Picture::gold_100, "A large pile of gold coins"},
            {99999, Picture::gold_100, "A large pile of gold coins"},
            {100000, Picture::gold_1000, "A very large pile of gold coins"},
            {999999, Picture::gold_1000, "A very large pile of gold coins"},
            {1000000, Picture::gold_10000, "A huge pile of gold coins"},
    };

    define_item_template(IT_BLANK, {.name = "blank", .flags = 0});
    for (const auto &r : rows) {
        INFO(r.silver, " silver");
        t.c->gold = 0;
        t.c.hand().hold_money(r.silver);
        const std::string logs = logged([&] { t.does(ACT_DROP); });
        CHECK(has(logs, "Dropped " + std::to_string(r.silver / 100) + "G " + std::to_string(r.silver % 100) + "S"));
        CHECK(t.c->cerrno == ERR_SUCCESS);
        CHECK(t.c.hand().empty());
        Item heap(on_tile(Doer::fx, Doer::fy));
        REQUIRE(heap);
        CHECK(std::string(heap->description) == r.text);
        CHECK(std::string(heap->reference) == "some money");
        CHECK(heap->sprite[0] == game().sprites.number(r.picture));
        CHECK(heap->flags == (IF_TAKE | IF_LOOK | IF_MONEY));
        t.does(ACT_PICKUP);
        CHECK(t.c->gold == r.silver);
    }

    world.item_templates[IT_BLANK].used = USE_EMPTY; /* when no item can be made of it, he keeps it */
    t.c.hand().hold_money(50);
    logged([&] { t.does(ACT_DROP); });
    CHECK(t.c->cerrno == ERR_FAILED);
    CHECK(t.c.hand().money() == 50);
    CHECK(on_tile(Doer::fx, Doer::fy) == 0);
}

TEST_CASE("giving: to whoever is on the tile in front, or coming to it")
{
    for (const Facing &f : straight) {
        for (bool arriving : {false, true}) {
            INFO("facing ", f.dir, " arriving ", arriving);
            Doer t;
            Character taker = make_player({.name = "Bob", .x = ARENA_X + 5, .y = ARENA_Y + 5});
            Item it = carry_item(t.c, Carried::hand);

            t.c->dir = (unsigned char)f.dir;
            CHECK(t.does(ACT_GIVE) == "Your target moved away!\n");
            CHECK(t.c.hand().holds(it));
            (arriving ? Tile::at(ARENA_X + f.dx, ARENA_Y + f.dy)->to_ch
                      : Tile::at(ARENA_X + f.dx, ARENA_Y + f.dy)->ch) = (unsigned)taker.nr();
            t.does(ACT_GIVE);
            CHECK(it->carried == (unsigned)taker.nr());
            CHECK(t.c.hand().empty());
        }
    }
}

TEST_CASE("giving: facing askew it is logged as a mistake")
{
    Doer t;
    make_npc({.name = "Bob", .x = Doer::fx, .y = Doer::fy});
    carry_item(t.c, Carried::hand);

    t.c->dir = DX_LEFTDOWN;
    CHECK(has(logged([&] { t.does(ACT_GIVE); }), "Unknown dir 6"));
    CHECK(t.c->cerrno == ERR_FAILED);
    t.c->dir = DX_RIGHT;
    t.does(ACT_GIVE);
    CHECK(t.c.hand().empty());
}

TEST_CASE("using: the item in front, if it can be used at all")
{
    for (const Facing &f : straight) {
        INFO("facing ", f.dir);
        Doer t;

        t.c->dir = (unsigned char)f.dir;
        t.does(ACT_USE);
        CHECK(t.c->cerrno == ERR_FAILED); /* nothing there */
        Item lamp = lay(ARENA_X + f.dx, ARENA_Y + f.dy, {.flags = IF_USEACTIVATE});
        lamp->duration = 100;
        t.does(ACT_USE);
        CHECK(t.c->cerrno == ERR_FAILED); /* not for use */
        CHECK(lamp->active == 0);
        lamp->flags |= IF_USE;
        t.does(ACT_USE);
        CHECK(t.c->cerrno == ERR_SUCCESS);
        CHECK(lamp->active == 100);
    }

    Doer t;
    Item lamp = lay(Doer::fx, Doer::fy, {.flags = IF_USE | IF_USEACTIVATE});
    t.c->dir = DX_RIGHTUP;
    t.does(ACT_USE);
    CHECK(t.c->cerrno == ERR_FAILED);
    CHECK(lamp->active == 0);
}

TEST_CASE("using: what a player could take is not used where it lies; an NPC sees to a lamp that could be taken")
{
    Doer t;
    Item scroll = lay(Doer::fx, Doer::fy, {.flags = IF_TAKE | IF_USE | IF_USESPECIAL, .driver = IDR_MANASCROLL});

    ScrollData(scroll).set_amount(1);
    t.c->mana[ST_BARE] = 60;
    t.c->mana[ST_MAX] = 200;
    t.does(ACT_USE);
    CHECK(t.c->cerrno == ERR_FAILED);
    CHECK(t.c->mana[ST_BARE] == 60);
    CHECK(scroll->used == USE_ACTIVE);
    CHECK(on_tile(Doer::fx, Doer::fy) == (unsigned)scroll.nr());

    t.does(ACT_PICKUP);
    scroll.use(t.c, true); /* from the backpack it works */
    CHECK(t.c->mana[ST_BARE] == 61);
    CHECK(scroll->used == USE_EMPTY);

    Item lamp = lay(Doer::fx, Doer::fy, {.flags = IF_TAKE | IF_USE | IF_USEACTIVATE});
    lamp->duration = 100;
    t.c->flags &= ~(unsigned long long)CF_PLAYER;
    t.does(ACT_USE);
    CHECK(t.c->cerrno == ERR_SUCCESS);
    CHECK(lamp->active == 100);
}

TEST_CASE("bowing and waving: he, those around him and the log hear of it")
{
    for (bool bow : {true, false}) {
        INFO("bow ", bow);
        Doer t;
        ClientPlayer other({.name = "Bob", .x = ARENA_X + 3, .y = ARENA_Y}, MAXPLAYER - 2);
        std::string told_me;
        const std::string logs = logged([&] { told_me = t.does(bow ? ACT_BOW : ACT_WAVE); });

        CHECK(told_me == (bow ? "You bow deeply.\n" : "You wave happily.\n"));
        CHECK(all_told(other.ear) == (bow ? "Ann bows deeply.\n" : "Ann waves happily.\n"));
        CHECK(has(logs, bow ? "Bows" : "Waves"));
        CHECK(t.c->cerrno == ERR_SUCCESS);
    }
}

namespace {

/* an NPC beside the player, which wakes up for a minute when it notices him */
struct Watcher {
    Character npc = make_npc({.name = "Watcher", .skill = 50, .x = ARENA_X, .y = ARENA_Y + 2});

    bool notices(const std::function<void()> &f)
    {
        npc->any.awake = 0;
        f();
        return npc->any.awake == minutes(1);
    }
};

} // namespace

TEST_CASE("every action and every turn: NPCs around notice him when it is over")
{
    Doer t;
    Watcher watcher;

    CHECK_FALSE(watcher.notices([] {}));
    for (int code : {ACT_ATTACK, ACT_PICKUP, ACT_DROP, ACT_GIVE, ACT_USE, ACT_BOW, ACT_WAVE, ACT_SKILL}) {
        INFO("action ", code);
        CHECK(watcher.notices([&] { t.does(code); }));
    }
    t.c->speed = 0;
    t.c->status = 99; /* a turn's last frame */
    CHECK(watcher.notices([&] { t.c.act(); }));
}

TEST_CASE("using a skill: the one that was asked for; one he has not is refused")
{
    Doer t;

    define_item_template(IT_BLANK, {.name = "blank"});
    t.c->skill[SK_LIGHT][ST_BARE] = 0;
    t.c->skill_target2 = SK_LIGHT;
    CHECK(t.does(ACT_SKILL) == "You cannot use this skill/spell.\n");
    t.c->skill[SK_LIGHT][ST_BARE] = 50;
    CHECK_FALSE(has(t.does(ACT_SKILL), "You cannot use this"));
    CHECK(t.c->spell[0] != 0);
}

TEST_CASE("a frame's end: an action code that is none is logged and fails")
{
    Doer t;

    for (int code : {-1, 10}) {
        INFO("code ", code);
        CHECK(action_by_code(code) == nullptr);
        t.c->speed = 0;
        t.c->status = 167;
        t.c->status2 = (short)code;
        CHECK(has(logged([&] { t.c.act(); }), "unknown status2 " + std::to_string(code)));
        CHECK(t.c->status < 8);
    }
}

/* ---- the pace ---- */

TEST_CASE("the pace: of twenty ticks a character of speed n moves on in twenty less n")
{
    BlankWorld w;
    Character c = make_player({});

    c->dir = DX_UP;
    for (int speed = 0; speed < 20; speed++) {
        INFO("speed ", speed);
        int moved = 0;
        c->speed = (short)speed;
        for (int n = 0; n < 20; n++) {
            c->status = 160;
            c.act();
            moved += c->status == 161;
            game().tick_counters.advance();
        }
        CHECK(moved == 20 - speed);
    }
}

TEST_CASE("stunned or turned to stone he does not move on, whatever he was doing")
{
    BlankWorld w;
    Character c = make_player({});

    c->speed = 0;
    for (int status : {0, 160, 167}) {
        INFO("status ", status);
        c->dir = DX_DOWN;
        c->status2 = ACT_BOW;
        c.walk_to(ARENA_X + 5, ARENA_Y);
        c->status = (short)status;
        c->stunned = 1;
        c.act();
        CHECK(c->status == status);
        c->stunned = 0;
        c->flags |= CF_STONED;
        c.act();
        CHECK(c->status == status);
        c->flags &= ~CF_STONED;
        c.act();
        CHECK(c->status != status);
    }
}

TEST_CASE("standing still he is noticed every sixteenth tick, each character on its own")
{
    Doer t;
    Watcher watcher;

    for (int n = 0; n < 32; n++) {
        INFO("tick ", n);
        globals()->ticker = 1000 + n;
        CHECK(watcher.notices([&] { t.c.act_idle(); }) == ((1000 + n) % 16 == t.c.nr() % 16));
    }
}

/* ---- orders, from the start to the end ---- */

namespace {

/* the order c has, and how its last one ended */
struct Outcome {
    int order, last;
};
bool operator==(const Outcome &a, const Outcome &b)
{
    return a.order == b.order && a.last == b.last;
}

/* c thinks once with this order: what is left of it */
Outcome thinks(Character c, int order, int target1, int target2)
{
    c->misc_action = (unsigned)order;
    c->misc_target1 = (unsigned)target1;
    c->misc_target2 = (unsigned)target2;
    c->last_action = 0;
    c->cerrno = ERR_NONE;
    c->status = c->status2 = 0;
    c.follow_orders();
    return {(int)c->misc_action, (int)c->last_action};
}

const Outcome done = {DR_IDLE, ERR_SUCCESS}, failed = {DR_IDLE, ERR_FAILED};

} // namespace

TEST_CASE("orders: one goes on while he is on his way, and ends when the action begins or cannot")
{
    Doer t;
    const int far = ARENA_X + 5;

    lay(Doer::fx, Doer::fy);
    CHECK(thinks(t.c, DR_PICKUP, Doer::fx, Doer::fy) == done);
    CHECK(t.c->status2 == ACT_PICKUP);
    CHECK(thinks(t.c, DR_PICKUP, far, ARENA_Y + 3) == Outcome{DR_PICKUP, 0});
    CHECK(t.c->status != 0); /* he walks or turns */
    Tile::at(t.c->tox, t.c->toy)->to_ch = 0;
    carry_item(t.c, Carried::hand);
    CHECK(thinks(t.c, DR_PICKUP, Doer::fx, Doer::fy) == failed); /* his hand is full */

    CHECK(thinks(t.c, DR_DROP, Doer::fx, Doer::fy) == done);
    CHECK(t.c->status2 == ACT_DROP);
    t.c.hand().clear();
    CHECK(thinks(t.c, DR_DROP, Doer::fx, Doer::fy) == failed); /* nothing to drop */

    CHECK(thinks(t.c, DR_USE, Doer::fx, Doer::fy) == done);
    CHECK(t.c->status2 == ACT_USE);
}

TEST_CASE("orders: he keeps digging at a mine wall")
{
    Doer t;
    Item wall = lay(Doer::fx, Doer::fy, {.flags = IF_USE, .driver = IDR_MINEWALL});

    CHECK(thinks(t.c, DR_USE, Doer::fx, Doer::fy) == Outcome{DR_USE, ERR_SUCCESS});
    wall->driver = IDR_DOOR;
    CHECK(thinks(t.c, DR_USE, Doer::fx, Doer::fy) == done);
}

TEST_CASE("orders: giving goes on until the hand is empty, and fails when the taker is gone")
{
    Doer t;
    Character taker = make_player({.name = "Bob", .x = Doer::fx, .y = Doer::fy});

    carry_item(t.c, Carried::hand);
    CHECK(thinks(t.c, DR_GIVE, taker.nr(), 0) == Outcome{DR_GIVE, 0});
    CHECK(t.c->status2 == ACT_GIVE);
    t.c.hand().clear();
    CHECK(thinks(t.c, DR_GIVE, taker.nr(), 0) == done);
    carry_item(t.c, Carried::hand);
    taker->used = USE_NONACTIVE;
    CHECK(thinks(t.c, DR_GIVE, taker.nr(), 0) == failed);
}

TEST_CASE("orders: a gesture needs a straight facing; he turns there first")
{
    Doer t;
    const struct {
        int facing, turn; /* the first frame of the turn to left, down, up and right */
    } askew[] = {{DX_LEFTUP, 100}, {DX_LEFTDOWN, 140}, {DX_RIGHTUP, 148}, {DX_RIGHTDOWN, 124}};

    for (int order : {DR_BOW, DR_WAVE}) {
        INFO("order ", order);
        for (const auto &a : askew) {
            INFO("facing ", a.facing);
            t.c->dir = (unsigned char)a.facing;
            CHECK(thinks(t.c, order, 0, 0) == Outcome{order, 0});
            CHECK(t.c->status == a.turn);
        }
        t.c->dir = DX_LEFT;
        CHECK(thinks(t.c, order, 0, 0) == done);
        CHECK(t.c->status2 == (order == DR_BOW ? ACT_BOW : ACT_WAVE));
    }
}

TEST_CASE("orders: the time each takes is counted as a task of its own")
{
    const struct {
        int order;
        const char *task;
    } timed[] = {{DR_DROP, "drv_dropto"}, {DR_PICKUP, "drv_pickup"}, {DR_GIVE, "drv_give"}, {DR_USE, "drv_use"},
                 {DR_BOW, "drv_bow"},     {DR_WAVE, "drv_wave"},     {DR_TURN, "drv_turn"}};
    Doer t;
    Listener ear(MAXPLAYER - 1);

    ear.attach(t.c.nr());
    t.c->flags |= CF_PROF;
    for (const auto &r : timed) {
        INFO("order ", r.order);
        game().profiler.clear();
        thinks(t.c, r.order, r.order == DR_GIVE ? t.c.nr() : Doer::fx, Doer::fy);
        all_told(ear);
        for (int n = 0; n < TICKS * Profiler::PROF_FREQ; n++) {
            game().profiler.tick();
        }
        const std::string report = all_told(ear);
        for (const auto &other : timed) {
            INFO("task ", other.task);
            CHECK(has(report, other.task) == (other.order == r.order));
        }
    }
}

TEST_CASE("orders: he turns until he faces the spot; his own tile is no way to turn")
{
    Doer t;

    CHECK(thinks(t.c, DR_TURN, ARENA_X, ARENA_Y + 1) == Outcome{DR_TURN, 0});
    CHECK(t.c->status != 0); /* it began */
    CHECK(thinks(t.c, DR_TURN, ARENA_X + 7, ARENA_Y) == done);
    CHECK(t.c->status == 0);
    CHECK(thinks(t.c, DR_TURN, ARENA_X, ARENA_Y) == Outcome{DR_TURN, ERR_FAILED});
    CHECK(t.c->status == 0);
}

TEST_CASE("orders: a code that is none is logged and forgotten")
{
    Doer t;

    Outcome left{};
    CHECK(has(logged([&] { left = thinks(t.c, DR_TURN + 1, 0, 0); }), "unknown misc_action 8"));
    CHECK(left.order == DR_IDLE);
}

TEST_CASE("orders: a skill asked for is used facing straight, once")
{
    Doer t;

    t.c->skill_nr = SK_LIGHT;
    t.c->dir = DX_LEFTUP;
    CHECK(thinks(t.c, DR_IDLE, 0, 0) == Outcome{DR_IDLE, 0});
    CHECK(t.c->skill_nr == SK_LIGHT);
    CHECK(t.c->status == 100);
    t.c->dir = DX_LEFT;
    CHECK(thinks(t.c, DR_IDLE, 0, 0) == done);
    CHECK(t.c->skill_nr == 0);
    CHECK(t.c->skill_target2 == SK_LIGHT);
    CHECK(t.c->status2 == ACT_SKILL);
}

TEST_CASE("orders: he goes where he was sent, and gives it up when there is no way")
{
    Doer t;

    t.c.walk_to(ARENA_X + 5, ARENA_Y);
    CHECK(thinks(t.c, DR_IDLE, 0, 0) == Outcome{DR_IDLE, 0});
    CHECK(t.c->goto_x == ARENA_X + 5);
    CHECK(t.c->status != 0);
    Tile::at(t.c->tox, t.c->toy)->to_ch = 0;

    t.c.walk_to(ARENA_X, ARENA_Y);
    CHECK(thinks(t.c, DR_IDLE, 0, 0) == done); /* he is there */
    CHECK_FALSE(t.c.is_walking());

    for (int dy = -1; dy <= 1; dy++) {
        for (int dx = -1; dx <= 1; dx++) {
            Tile::at(ARENA_X + dx, ARENA_Y + dy)->flags |= MF_MOVEBLOCK;
        }
    }
    t.c.walk_to(ARENA_X + 5, ARENA_Y);
    CHECK(thinks(t.c, DR_IDLE, 0, 0) == failed);
    CHECK_FALSE(t.c.is_walking());
}

TEST_CASE("orders: the map's corner is a place to be sent to like any other: he tries, and finds no way")
{
    Doer t;

    t.c.walk_to(0, 0);
    CHECK(t.c.is_walking());
    CHECK(thinks(t.c, DR_IDLE, 0, 0) == failed);
    CHECK_FALSE(t.c.is_walking());
}

TEST_CASE("orders: he goes on attacking until he cannot any more")
{
    Doer t;
    Character foe = make_npc({.name = "Foe", .x = Doer::fx, .y = Doer::fy});

    t.c->attack_cn = (unsigned short)foe.nr();
    CHECK(thinks(t.c, DR_IDLE, 0, 0) == done);
    CHECK(t.c->status == 184);
    CHECK(t.c->attack_cn == foe.nr());

    t.c->dir = DX_LEFT;
    CHECK(thinks(t.c, DR_IDLE, 0, 0) == Outcome{DR_IDLE, 0}); /* he turns to him first */
    CHECK(t.c->attack_cn == foe.nr());

    foe->flags |= CF_STONED;
    CHECK(thinks(t.c, DR_IDLE, 0, 0) == failed);
    CHECK(t.c->attack_cn == 0);
}

TEST_CASE(
        "chasing: he heads for where the foe will be, the further away and the less he comes nearer the further ahead")
{
    Doer t;
    Character foe = make_npc({.name = "Foe", .x = ARENA_X + 15, .y = ARENA_Y});
    /* shut in, he finds no way, and what he did not reach is noted */
    for (const Facing &f : straight) {
        Tile::at(ARENA_X + f.dx, ARENA_Y + f.dy)->flags |= MF_MOVEBLOCK;
    }
    const struct {
        int away, nearer, ahead; /* tiles between them, how many he comes nearer, how many times his step is added */
    } rows[] = {{22, 4, 8}, {22, 5, -1}, {21, -1, 8}, {20, -1, 5}, {20, 3, 5}, {20, 4, -1},
                {11, 3, 5}, {10, 2, 3},  {10, 3, -1}, {6, 2, 3},   {5, 1, 2},  {5, 2, -1},
                {4, 1, 2},  {3, 0, 1},   {3, -1, 1},  {3, 1, -1},  {4, -1, 2}};

    for (bool across : {false, true}) {
        for (const auto &r : rows) {
            INFO("away ", r.away, ", nearer by ", r.nearer, across ? ", in y" : ", in x");
            const int step = -r.nearer, along = (r.away + 1) / 2, aside = r.away - along; /* the foe is askew */
            game().map.remove(foe);
            REQUIRE(foe.place_at(ARENA_X + (across ? aside : along), ARENA_Y + (across ? along : aside)));
            foe->tox = (short)(foe->x + (across ? 0 : step));
            foe->toy = (short)(foe->y + (across ? step : 0));
            REQUIRE(t.c.sees(foe));
            t.c->unreach = 0;
            t.c->cerrno = ERR_NONE;
            CHECK(t.c.go_attack(foe) == -1);
            /* -1: not ahead at all, he goes to where the foe is */
            const int target = along + (r.ahead < 0 ? 0 : step + step * r.ahead);
            CHECK(t.c->unreachx == ARENA_X + (across ? aside : target));
            CHECK(t.c->unreachy == ARENA_Y + (across ? target : aside));
        }
    }
}

TEST_CASE("orders: from what the player asks for to what comes of it, tick by tick")
{
    Doer t;
    Character c = t.c;
    /* the message arrives; the game goes on until it has come true */
    auto until = [&](const merc_Envelope &e, const std::function<bool()> &happened) {
        t.me.send(e);
        CHECK_FALSE(happened());
        for (int n = 0; n < 400 && !happened(); n++) {
            t.me.ear.c.lasttick = t.me.ear.c.lasttick2 = globals()->ticker;
            tick();
            messages(t.me.ear);
        }
        return happened();
    };

    for (int y = ARENA_Y - 15; y <= ARENA_Y + 15; y++) { /* it is night when the game begins */
        for (int x = ARENA_X - 15; x <= ARENA_X + 15; x++) {
            Tile::at(x, y)->light = 200;
        }
    }
    CHECK(until(ask_move(ARENA_X + 3, ARENA_Y), [&] { return c->x == ARENA_X + 3 && c->y == ARENA_Y; }));
    CHECK(until(ask_turn(ARENA_X + 3, ARENA_Y + 1), [&] { return c->dir == DX_DOWN; }));
    Item it = lay(ARENA_X + 6, ARENA_Y + 2);
    CHECK(until(ask_pickup(ARENA_X + 6, ARENA_Y + 2), [&] { return it->carried == (unsigned)c.nr(); }));
    t.me.send(ask_inv(0, 0));
    REQUIRE(c.hand().holds(it));
    CHECK(until(ask_drop(ARENA_X + 2, ARENA_Y + 4), [&] { return on_tile(ARENA_X + 2, ARENA_Y + 4) != 0; }));
    /* a table he can only stand beside: he walks up to it, puts something on it and takes it again */
    Tile::at(ARENA_X - 2, ARENA_Y + 3)->fsprite = 1242;
    Tile::at(ARENA_X - 2, ARENA_Y + 3)->flags |= MF_MOVEBLOCK | MF_SURFACE;
    Item cup = carry_item(c, Carried::hand);
    CHECK(until(ask_drop(ARENA_X - 2, ARENA_Y + 3), [&] { return on_tile(ARENA_X - 2, ARENA_Y + 3) != 0; }));
    CHECK(until(ask_pickup(ARENA_X - 2, ARENA_Y + 3), [&] { return cup->carried == (unsigned)c.nr(); }));
    Item lamp = lay(ARENA_X, ARENA_Y, {.flags = IF_USE | IF_USEACTIVATE});
    lamp->duration = 100000;
    CHECK(until(ask_use(ARENA_X, ARENA_Y), [&] { return lamp->active != 0; }));
    Character bob = make_player({.name = "Bob", .x = ARENA_X + 4, .y = ARENA_Y - 3});
    Item gift = carry_item(c, Carried::hand);
    CHECK(until(ask_give(bob.nr()), [&] { return gift->carried == (unsigned)bob.nr(); }));
    Character rat = make_npc({.name = "Rat", .x = ARENA_X - 3, .y = ARENA_Y - 3});
    c->weapon_bonus = 20;
    c.update();
    CHECK(until(ask_attack(rat.nr()), [&] { return rat->a_hp < 100 * 1000 || rat->used != USE_ACTIVE; }));
}

/* ---- coming onto a tile and leaving it ---- */

namespace {

/* the player takes the last frame of his step to the right */
std::string steps_right(Doer &t)
{
    t.c->speed = 0;
    t.c->status = 47;
    t.c->tox = Doer::fx;
    t.c->toy = Doer::fy;
    Tile::at(Doer::fx, Doer::fy)->to_ch = (unsigned)t.c.nr();
    t.c->attack_cn = 77;
    t.c.walk_to(5, 6);
    t.c->use_nr = 3;
    t.c->skill_nr = 4;
    t.c->misc_action = DR_DROP;
    game().map.remove(t.c);
    t.c->frx = t.c->x;
    t.c->fry = t.c->y;
    t.c->x = t.c->tox;
    t.c->y = t.c->toy;
    game().map.place(t.c);
    return all_told(t.me.ear);
}

bool stands_at(Character c, int x, int y)
{
    int tiles = 0;

    for (int m = 0; m < MAPX * MAPY; m++) {
        tiles += Tile(m)->ch == (unsigned)c.nr();
        tiles += 10 * (Tile(m)->to_ch == (unsigned)c.nr());
    }
    return c->x == x && c->y == y && Tile::at(x, y)->ch == (unsigned)c.nr() && tiles == 1;
}

/* he has forgotten all he was going to do */
bool stopped(Character c)
{
    return !c->attack_cn && !c.is_walking() && !c->use_nr && !c->skill_nr && !c->misc_action;
}

} // namespace

TEST_CASE("stepping onto a tile: he and his light move there, and he goes on with what he was doing")
{
    Doer t;
    const int left_before = light_at(ARENA_X - 1, ARENA_Y), right_before = light_at(ARENA_X + 2, ARENA_Y);

    t.c->light = 50;
    game().map.add_light(ARENA_X, ARENA_Y, 50);
    REQUIRE(light_at(ARENA_X - 1, ARENA_Y) > left_before);
    const int beside = light_at(ARENA_X + 1, ARENA_Y);
    steps_right(t);
    CHECK(stands_at(t.c, Doer::fx, Doer::fy));
    CHECK_FALSE(stopped(t.c));
    CHECK(light_at(ARENA_X + 2, ARENA_Y) - right_before == beside - left_before);
}

TEST_CASE("stepping onto something: a gate lets him through to the tile behind it, or turns him back")
{
    const struct {
        const char *name;
        unsigned kindred;
        bool taken;
        int x;
    } rows[] = {{"let through", KIN_MERCENARY | KIN_MALE, false, ARENA_X + 2},
                {"the tile behind is taken", KIN_MERCENARY | KIN_MALE, true, ARENA_X},
                {"not for him", KIN_SEYAN_DU | KIN_MALE, false, ARENA_X}};

    for (const auto &r : rows) {
        INFO("row: ", r.name);
        Doer t;

        t.c->kindred = (int)r.kindred;
        lay(Doer::fx, Doer::fy, {.flags = IF_STEPACTION, .driver = IDR_LAB13GATE1});
        if (r.taken) {
            make_npc({.name = "Other", .x = ARENA_X + 2, .y = ARENA_Y});
        }
        const int dark = light_at(r.x, ARENA_Y);
        t.c->light = 50;
        game().map.add_light(ARENA_X, ARENA_Y, 50);
        steps_right(t);
        CHECK(stands_at(t.c, r.x, ARENA_Y));
        CHECK(stopped(t.c));
        CHECK(light_at(r.x, ARENA_Y) == dark + 50);
    }
}

TEST_CASE("stepping onto something: a floor portal takes him and his light to its target")
{
    Doer t;
    Item portal = lay(Doer::fx, Doer::fy, {.flags = IF_STEPACTION, .driver = IDR_FLOORPORTAL});
    const int dark = light_at(700, 700);

    TeleportData(portal).set_x(700);
    TeleportData(portal).set_y(700);
    t.c->light = 50;
    game().map.add_light(ARENA_X, ARENA_Y, 50);
    steps_right(t);
    CHECK(t.c->x == 700);
    CHECK(t.c->y == 700);
    CHECK(Tile::at(700, 700)->ch == (unsigned)t.c.nr());
    CHECK(Tile::at(Doer::fx, Doer::fy)->ch == 0);
    CHECK(light_at(700, 700) > dark);
}

TEST_CASE("stepping onto something: whoever a trap kills, or a god saves from it, is gone from there with his light")
{
    for (const bool saved : {false, true}) {
        INFO("saved ", saved);
        Doer t;
        const Item arrow = lay(Doer::fx, Doer::fy, {.flags = IF_STEPACTION, .driver = IDR_TRAP});

        t.c->light_bonus = 50;
        t.c.recompute();
        REQUIRE(t.c->light == 50);
        t.c->temple_x = t.c->temple_y = 700;
        t.c->a_hp = 600;
        t.c->luck = saved ? 10000 : 0; /* always: the chance is 50 % and one for each point */
        CHECK(has(steps_right(t), saved ? "A god reached down and saved you" : "that blow was fatal"));
        CHECK(stands_at(t.c, 700, 700));

        const Character lies(Tile::at(arrow->x, arrow->y).character());

        CHECK(static_cast<bool>(lies) == !saved);
        if (!saved) {
            CHECK(lies.is_body());
            CHECK(lies->corpse.owner == t.c.nr());
        }
        CHECK(broken_tiles().empty());
        CHECK(broken_light().empty());
    }
}

TEST_CASE("stepping onto something: a gate moves nobody onto a tile that somebody is about to enter, nor one who did "
          "not walk there")
{
    Doer t;

    t.c->kindred = KIN_MERCENARY | KIN_MALE;
    lay(Doer::fx, Doer::fy, {.flags = IF_STEPACTION, .driver = IDR_LAB13GATE1});
    const Character other = make_npc({.name = "Other", .x = ARENA_X + 3, .y = ARENA_Y});
    other->tox = ARENA_X + 2;
    Tile::at(ARENA_X + 2, ARENA_Y)->to_ch = (unsigned)other.nr();
    steps_right(t);
    CHECK(stands_at(t.c, ARENA_X, ARENA_Y));
    Tile::at(ARENA_X + 2, ARENA_Y)->to_ch = 0;

    for (const int from : {ARENA_X + 100, ARENA_X - 100, 0}) { /* where he walked last, far away */
        INFO("from ", from);
        t.c.transfer_to(ARENA_X - 10, ARENA_Y);
        t.c->frx = (short)from;
        CHECK(t.c.transfer_to(Doer::fx, Doer::fy));
        CHECK(stands_at(t.c, Doer::fx, Doer::fy));
    }
}

TEST_CASE("leaving a tile: what he stood on notices it; without a mark to be stepped on nothing does")
{
    for (bool step : {true, false}) {
        INFO("marked ", step);
        Doer t;

        define_item_template(IT_BLANK, {.name = "blank"});
        Item fire = lay(ARENA_X, ARENA_Y, {.flags = IF_STEPACTION, .driver = IDR_CAMPFIRE});
        fire.step_on(t.c);
        REQUIRE(t.c->spell[0] != 0); /* he burns */
        fire->flags = step ? IF_STEPACTION : 0;
        steps_right(t);
        CHECK((t.c->spell[0] == 0) == step);
    }
}

TEST_CASE("leaving a tile: the one he was going to is free again, but not when somebody else goes there by now")
{
    Doer t;
    const Tile next = Tile::at(Doer::fx, Doer::fy);
    const Character other = make_npc({.name = "Other", .x = ARENA_X + 3, .y = ARENA_Y});

    t.c->tox = Doer::fx;
    t.c->toy = Doer::fy;
    next->to_ch = (unsigned)t.c.nr();
    game().map.remove(t.c);
    CHECK(next->to_ch == 0);

    game().map.place(t.c);
    next->to_ch = (unsigned)other.nr();
    game().map.remove(t.c);
    CHECK(next->to_ch == (unsigned)other.nr());
}

TEST_CASE(
        "stepping onto a tile without magic: his magic fails and his spells end; elsewhere it returns, each told once")
{
    Doer t;
    Item spell = carry_item(t.c, Carried::pack, 0);
    Tile front = Tile::at(Doer::fx, Doer::fy);

    t.c->item[0] = 0;
    t.c->spell[0] = (unsigned)spell.nr();
    front->flags = MF_NOMAGIC;
    CHECK(steps_right(t) == "You feel your magic fail.\n");
    CHECK(t.c.has(CF_NOMAGIC));
    CHECK(t.c->spell[0] == 0);
    game().map.place(t.c);
    CHECK(all_told(t.me.ear).empty());

    front->flags = 0;
    t.c->flags &= ~CF_UPDATE;
    game().map.place(t.c);
    CHECK(all_told(t.me.ear) == "You feel your magic return.\n");
    CHECK_FALSE(t.c.has(CF_NOMAGIC));
    CHECK(t.c.has(CF_UPDATE));
    game().map.place(t.c);
    CHECK(all_told(t.me.ear).empty());
}

TEST_CASE("stepping onto a tile without magic: an amulet of the sun keeps his magic")
{
    for (int temp : {IT_SUN_AMULET, IT_BLACKSUN_AMULET}) {
        INFO("amulet ", temp);
        Doer t;

        carry_item(t.c, Carried::worn, WN_NECK)->temp = temp;
        Tile::at(Doer::fx, Doer::fy)->flags = MF_NOMAGIC;
        CHECK(steps_right(t).empty());
        CHECK_FALSE(t.c.has(CF_NOMAGIC));
    }
}

TEST_CASE("stepping onto a tavern's tile: a player leaves the game there and comes back there; an NPC walks on")
{
    Doer t;

    Tile::at(Doer::fx, Doer::fy)->flags = MF_TAVERN;
    steps_right(t);
    CHECK(t.c->used == USE_NONACTIVE);
    CHECK(t.c->tavern_x == Doer::fx);
    CHECK(t.c->tavern_y == Doer::fy);
    CHECK(t.me.ear.c.state == LoginState::exit);
    CHECK(Tile::at(Doer::fx, Doer::fy)->ch == 0);

    Character npc = make_npc({.name = "Rat", .x = ARENA_X, .y = ARENA_Y + 3});
    game().map.remove(npc);
    npc->x = Doer::fx;
    npc->y = Doer::fy;
    game().map.place(npc);
    CHECK(npc->used == USE_ACTIVE);
    CHECK(Tile::at(Doer::fx, Doer::fy)->ch == (unsigned)npc.nr());
}

TEST_CASE("stepping onto a death trap: he dies there")
{
    Doer t;

    t.c->temple_x = t.c->temple_y = 700; /* where he comes alive again */
    Tile::at(Doer::fx, Doer::fy)->flags = MF_DEATHTRAP;
    CHECK(has(steps_right(t), "You entered a Deathtrap. You are dead!\n"));
    int bodies = 0;
    for (Character co : Character::all()) {
        bodies += co.is_body() && co->corpse.owner == t.c.nr();
    }
    CHECK(bodies == 1);
    CHECK(t.c->x == 700);
    CHECK(t.c->y == 700);
}

TEST_CASE("stepping onto a death trap: with no room at his temple, or no temple, he wakes in the Temple of Skua, dead "
          "once")
{
    for (const bool walled : {true, false}) {
        INFO("walled ", walled);
        Doer t;

        t.c->temple_x = t.c->temple_y = walled ? 700 : 0;
        if (walled) {
            for (int y = 680; y < 720; y++) {
                for (int x = 680; x < 720; x++) {
                    Tile::at(x, y)->flags |= MF_MOVEBLOCK;
                }
            }
        }
        Tile::at(Doer::fx, Doer::fy)->flags = MF_DEATHTRAP;
        steps_right(t);
        int bodies = 0;
        for (Character co : Character::all()) {
            bodies += co.is_body() && co->corpse.owner == t.c.nr();
        }
        CHECK(bodies == 1);
        CHECK(std::abs(t.c->x - TEMPLE_OF_SKUA.x) + std::abs(t.c->y - TEMPLE_OF_SKUA.y) < 10);
    }
}

TEST_CASE("stepping onto a tile: NPCs around notice him")
{
    Doer t;
    Watcher watcher;

    CHECK(watcher.notices([&] { steps_right(t); }));
}
