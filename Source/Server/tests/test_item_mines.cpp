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
 * The walls of the mines (items/kinds/mines.cpp): what digging costs the
 * miner, what each tool does to the wall and to itself, and what is left
 * when a wall is broken, on a blank world.
 */
#include "testutil.h"

#include <string>

#include "core/server.h"
#include "app/game.h"
#include "game/items/item_data.h"
#include "game/items/kinds/item_kind.h"
#include "game/items/kinds/kinds.h"

#include "fixture.h"

namespace {

const int RUBBLE = FIXTURE_ITEM_TEMPLATE - 1; /* what a broken wall turns into */
const int WALL_X = ARENA_X + 1, WALL_Y = ARENA_Y;

std::string all_told(Listener &l)
{
    std::string all;

    for (const std::string &line : told(l)) {
        all += line;
    }
    return all;
}

int effects_of(int type)
{
    int n = 0;

    for (int i = 1; i < MAXEFFECT; i++) {
        n += Effect(i)->used != USE_EMPTY && Effect(i)->type == type;
    }
    return n;
}

struct Miner {
    Listener ear{MAXPLAYER - 1};
    Character c;

    Miner() : c(make_player({.name = "Miner", .attrib = 100}))
    {
        ear.attach(c.nr());
        told(ear);
    }
};

/* a wall with this much strength, which turns into the rubble template when broken */
Item wall(int driver, int hp, int rebuild = 0)
{
    define_item_template(RUBBLE, {.name = "rubble", .flags = IF_TAKE});
    Item w = make_item({.name = "wall", .flags = IF_USE | IF_USESPECIAL, .driver = driver, .x = WALL_X, .y = WALL_Y});

    MineWallData(w).set_next(RUBBLE);
    MineWallData(w).set_hp(hp);
    MineWallData(w).set_rebuild(rebuild);
    return w;
}

int use(Character c, Item it)
{
    return item_kind(it->driver).use(c, it);
}

Item tool(Character c, int temp)
{
    Item t = carry_item(c, Carried::worn, WN_RHAND, {.name = "tool"});

    t->temp = temp;
    t->max_damage = 100000;
    return t;
}

} // namespace

TEST_CASE("mine walls: digging costs a thousand endurance, and a miner under fifteen hundred is too tired")
{
    BlankWorld w;
    Miner m;
    Item wl = wall(IDR_MINEWALL, 100000);

    m.c->a_end = 1499;
    CHECK(use(m.c, wl) == 0);
    CHECK(m.c->a_end == 1499);
    CHECK(all_told(m.ear).find("You're too exhausted to continue digging.") != std::string::npos);
    CHECK(m.c->misc_action == DR_IDLE);

    m.c->a_end = 5000;
    tool(m.c, IT_PICKAXE);
    CHECK(use(m.c, wl) == 0);
    CHECK(m.c->a_end == 4000);
}

TEST_CASE("mine walls: a pickaxe doubles the strength and wears a little, any other weapon quarters it and wears much")
{
    struct Row {
        const char *what;
        int temp;
        int wall_loss; /* strength 100 */
        int wear;
    };
    const Row rows[] = {
            {"a pickaxe", IT_PICKAXE, 200, 100 / 10 / 4 + 1},
            {"a sword", IT_BRONZE_HELMET, 25, 100 * 10 / 4 + 1},
    };

    for (const Row &r : rows) {
        BlankWorld w;
        Miner m;
        Item wl = wall(IDR_MINEWALL, 1000);
        Item t = tool(m.c, r.temp);

        INFO(std::string(r.what));
        m.c->a_end = 10000;
        CHECK(use(m.c, wl) == 0);
        CHECK(MineWallData(wl).hp() == (unsigned)(1000 - r.wall_loss));
        CHECK(t->current_damage == (unsigned)r.wear);
        CHECK(wl->temp != RUBBLE);
    }
}

TEST_CASE("mine walls: bare hands do a tenth and cost five hundred hitpoints, and a miner with under ten thousand will "
          "not")
{
    BlankWorld w;
    Miner m;
    Item wl = wall(IDR_MINEWALL, 1000);

    m.c->a_end = 10000;
    m.c->a_hp = 20000;
    CHECK(use(m.c, wl) == 0);
    CHECK(MineWallData(wl).hp() == 990u);
    CHECK(m.c->a_hp == 19500);

    m.c->a_hp = 9999;
    m.c->a_end = 10000;
    CHECK(use(m.c, wl) == 0);
    CHECK(MineWallData(wl).hp() == 990u);
    CHECK(m.c->a_hp == 9999);
    CHECK(m.c->a_end == 9000); /* the endurance was already paid */
    CHECK(all_told(m.ear).find("beating at this wall with your bare hands") != std::string::npos);
    CHECK(m.c->misc_action == DR_IDLE);
}

TEST_CASE("mine walls: a wall that is worn through becomes its next template where it stood")
{
    BlankWorld w;
    Miner m;

    ItemTemplate(RUBBLE)->data[IDD_MINE_STATE] = 3;
    Item wl = wall(IDR_MINEWALL, 150);

    m.c->a_end = 10000;
    tool(m.c, IT_PICKAXE); /* 200 against 150 */
    CHECK(use(m.c, wl) == 0);
    CHECK(wl->temp == RUBBLE);
    CHECK(std::string(wl->name) == "rubble");
    CHECK(wl->x == WALL_X);
    CHECK(wl->y == WALL_Y);
    CHECK(Tile::at(WALL_X, WALL_Y)->it == (unsigned)wl.nr());
    CHECK(wl->driver != IDR_MINEWALL);
    CHECK(effects_of(FX_RESPAWNITEM) == 0);
}

TEST_CASE("mine walls: one that is rebuilt comes back fifteen minutes after it breaks")
{
    BlankWorld w;
    Miner m;
    Item wl = wall(IDR_MINEWALL, 1, 1);
    const int temp = wl->temp;

    m.c->a_end = 10000;
    CHECK(use(m.c, wl) == 0);
    CHECK(effects_of(FX_RESPAWNITEM) == 1);
    for (int i = 1; i < MAXEFFECT; i++) {
        if (Effect(i)->used != USE_EMPTY && Effect(i)->type == FX_RESPAWNITEM) {
            CHECK(Effect(i)->data[0] == (unsigned)WALL_X);
            CHECK(Effect(i)->data[1] == (unsigned)WALL_Y);
            CHECK(Effect(i)->data[2] == (unsigned)temp);
        }
    }
}

TEST_CASE(
        "fast mine walls: one on the ground goes at once and comes back in fifteen minutes; one carried is left alone")
{
    BlankWorld w;
    Miner m;
    Item wl = wall(IDR_MINEWALLFAST, 1);

    CHECK(use(m.c, wl) == 1);
    CHECK(wl->used == USE_EMPTY);
    CHECK(Tile::at(WALL_X, WALL_Y)->it == 0u);
    CHECK(effects_of(FX_RESPAWNITEM) == 1);

    Item carried = carry_item(m.c, Carried::pack, 3, {.name = "wall", .driver = IDR_MINEWALLFAST});

    CHECK(use(m.c, carried) == 0);
    CHECK(carried->used == USE_ACTIVE);
    CHECK(effects_of(FX_RESPAWNITEM) == 1);
}

TEST_CASE("mine walls: fifteen hundred endurance is enough, and a wall whose strength just equals the blow is broken")
{
    BlankWorld w;
    Miner m;
    Item wl = wall(IDR_MINEWALL, 200);

    m.c->a_end = 1500;
    tool(m.c, IT_PICKAXE); /* strength 100 doubled: exactly 200 */
    CHECK(use(m.c, wl) == 0);
    CHECK(m.c->a_end == 500);
    CHECK(wl->temp == RUBBLE);
}

TEST_CASE("mine walls: a worn-through wall that is carried is marked for the carrier's screen")
{
    BlankWorld w;
    Miner m;

    define_item_template(RUBBLE, {.name = "rubble", .flags = IF_TAKE});
    Item wl = carry_item(m.c, Carried::pack, 3, {.name = "wall", .driver = IDR_MINEWALL});

    MineWallData(wl).set_next(RUBBLE);
    MineWallData(wl).set_hp(1);
    m.c->a_end = 10000;
    tool(m.c, IT_PICKAXE);
    use(m.c, wl);
    CHECK(wl->temp == RUBBLE);
    CHECK((wl->flags & IF_UPDATE) != 0u);
    CHECK(wl->carried == (unsigned)m.c.nr());
}
