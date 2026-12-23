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
 * Build mode (#build, god_build.cpp): in it a god's inventory and hand hold
 * markers (map flags, sprites) and template numbers, not items. Code
 * that would take them for item numbers is kept away from them: a death,
 * a tavern tile, #tavern and logging out end build mode first, the shop and depot commands and swapping with a
 * worn slot are ignored, giving with something in the hand fails, a
 * builder takes no items (gold still arrives), a turn shows a tile's
 * values only for a tile on the map, and the hand's marker is never an item
 * (c.hand().item() is none in build mode), even a template number that is
 * also a real item's.
 */
#include "Common/placed_item.h"
#include "testutil.h"

#include <string>
#include <vector>

#include "core/server.h"
#include "app/game.h"

#include "client_player.h"
#include "command_speaker.h"
#include "game/items/item_data.h"
#include "game/god/god.h"
#include "game/items/kinds/item_kind.h"

namespace {

constexpr int OWN_SLOT = 3;

/* a god who builds, a marker in the hand and a thing of his own put away */
struct BuildingGod {
    BlankWorld w;
    ClientPlayer me{{.name = "Zeus", .flags = CF_GOD}};
    Character c = me.c;
    Item own = carry_item(c, Carried::pack, OWN_SLOT, {.name = "sword"});

    BuildingGod()
    {
        god_build(c, 0); /* the flag markers */
        REQUIRE(c.is_building());
        REQUIRE(c->item[OWN_SLOT] != (unsigned)own.nr());
        c.hand().hold_marker(c->item[0]);
        REQUIRE_FALSE(c.hand().empty());
        messages(me.ear);
    }
    /* everything he has in the backpack and the hand */
    std::vector<unsigned> held() const
    {
        std::vector<unsigned> all(c->item, c->item + MAXINV);

        all.push_back(c->citem);
        return all;
    }
};

/* the body he left when he died */
Character body_of(Character c)
{
    for (Character co : Character::all()) {
        if (co.is_body() && co->corpse.owner == c.nr()) {
            return co;
        }
    }
    return Character();
}

} // namespace

TEST_CASE("build mode: dying ends it first; the god's things come back, and go to the grave or stay like any other's")
{
    BuildingGod g;

    g.c.die(Character());
    CHECK_FALSE(g.c.is_building());
    const Character body = body_of(g.c);
    REQUIRE(body);
    const Character has_it = g.own.carried();
    CHECK((has_it == g.c) != (has_it == body));
    for (Character who : {g.c, body}) {
        for (int n = 0; n < MAXINV; n++) {
            INFO("slot ", n);
            CHECK(who->item[n] == (who == has_it && n == OWN_SLOT ? (unsigned)g.own.nr() : 0u));
        }
        CHECK(who.hand().empty());
    }
}

TEST_CASE("build mode: a tavern, #tavern and logging out end it first")
{
    const struct {
        const char *name;
        void (*leave)(BuildingGod &g);
    } rows[] = {
            {"a tavern tile",
             [](BuildingGod &g) {
                 game().map.remove(g.c);
                 Tile::at(ARENA_X + 1, ARENA_Y)->flags |= MF_TAVERN;
                 g.c->x = ARENA_X + 1;
                 game().map.place(g.c);
                 CHECK(g.c->tavern_x == ARENA_X + 1);
             }},
            {"#tavern",
             [](BuildingGod &g) {
                 god_tavern(g.c);
                 CHECK(g.c->tavern_x == ARENA_X);
             }},
            {"logging out", [](BuildingGod &g) { game().login.log_out(g.c, g.c->connection, LO_TAVERN); }},
    };

    for (const auto &r : rows) {
        INFO(r.name);
        BuildingGod g;
        const Character holder(g.c->player.companion); /* it keeps his things while he builds */

        REQUIRE(holder);
        capture_stderr([&] { r.leave(g); });
        CHECK_FALSE(g.c.is_building());
        CHECK(g.c->used == USE_NONACTIVE);
        CHECK(g.own.carried() == g.c);
        CHECK(g.c.hand().empty());
        CHECK(g.c->player.companion == 0);
        CHECK(holder->used == USE_EMPTY);
        for (int n = 0; n < MAXINV; n++) {
            INFO("slot ", n);
            CHECK(g.c->item[n] == (n == OWN_SLOT ? (unsigned)g.own.nr() : 0u));
        }
    }
}

TEST_CASE("build mode: leaving it outside build mode changes nothing")
{
    BlankWorld w;
    Character c = make_player({.name = "Ann"}), ghost = make_npc({.name = "Ghost", .x = ARENA_X + 1});
    Item sword = carry_item(c, Carried::pack, 0);

    c->player.companion = ghost.nr(); /* linked as the holder of his things would be */
    c.leave_build_mode();
    CHECK(c->player.companion == ghost.nr());
    CHECK(ghost->used == USE_ACTIVE);
    CHECK(c->item[0] == (unsigned)sword.nr());
}

TEST_CASE("build mode: the shop and depot commands are ignored")
{
    BuildingGod g;
    Character keeper = make_npc({.name = "Keeper", .flags = CF_MERCHANT, .x = ARENA_X + 1});
    Item ware = make_item({.value = 1, .carrier = keeper});

    g.c->gold = 100000;
    Tile(g.c.pos())->flags |= MF_BANK;
    const auto before = g.held();
    for (int nr : {0, 5, 39, 60, 61, 62, 100}) {
        INFO("place ", nr);
        CHECK(g.me.answers(ask_shop((unsigned)keeper.nr(), false, nr)).empty());
        CHECK(g.me.answers(ask_shop((unsigned)g.c.nr(), true, nr)).empty());
    }
    CHECK(g.held() == before);
    CHECK(g.c->gold == 100000);
    CHECK(ware.carried() == keeper);
    for (auto [slot, it] : g.c.depot()) {
        FAIL_CHECK("in the depot: " << it->name);
    }
}

TEST_CASE("build mode: a turn shows the tile's values only for a tile on the map")
{
    BuildingGod g;

    CHECK(has(g.me.send(ask_turn(501, 502)), "x=501, y=502"));
    CHECK(g.c->misc_action == DR_TURN);
    for (auto [x, y] : {std::pair{65535, 65535}, {MAPX, 10}, {10, MAPY}, {MAPX - 1, MAPY}}) {
        INFO(x, ",", y);
        g.c->misc_action = 0;
        CHECK_FALSE(has(g.me.send(ask_turn((unsigned)x, (unsigned)y)), "x="));
        CHECK(g.c->misc_action == DR_TURN); /* he still turns */
        CHECK(g.c->misc_target1 == (unsigned)x);
    }
}

/* giving would take the marker for an item; using looks at the hand only through
   c.hand().item(), which a marker never passes as a sane item (pinned here too) */
TEST_CASE("build mode: giving or using with a marker in the hand does nothing")
{
    for (const bool giving : {true, false}) {
        INFO(std::string(giving ? "giving" : "using a locked door"));
        BuildingGod g;
        Character bob = make_npc({.name = "Bob", .x = ARENA_X + 1});
        Item door = make_item({.name = "door",
                               .flags = IF_USE | IF_USESPECIAL | IF_MOVEBLOCK,
                               .driver = IDR_DOOR,
                               .x = ARENA_X,
                               .y = ARENA_Y + 1});
        const unsigned marker = g.c->citem;

        DoorData(door).set_key(77);
        door->active = 0;
        g.me.send(giving ? ask_give(bob.nr()) : ask_use(ARENA_X, ARENA_Y + 1));
        for (int t = 0; t < 60; t++) { /* the tick carries the action out */
            g.c.act();
            globals()->ticker++;
        }
        CHECK(g.c->citem == marker);
        CHECK(bob.hand().empty());
        CHECK(door->active == 0u);
    }
}

TEST_CASE("build mode: swapping the hand with a worn slot is ignored")
{
    BuildingGod g;
    Item coat = carry_item(g.c, Carried::worn, WN_BODY, {.flags = IF_TAKE | IF_ARMOR, .placement = PL_BODY});

    for (const bool empty_hand : {false, true}) { /* the worn item would be lost in the build hand */
        INFO("empty hand ", empty_hand);
        if (empty_hand) {
            g.c.hand().clear();
        }
        const auto before = g.held();
        for (int slot : {0, WN_BODY, MAXWORN - 1}) {
            g.me.send(ask_inv(1, slot));
        }
        CHECK(g.held() == before);
        CHECK(g.c->worn[WN_BODY] == (unsigned)coat.nr());
        CHECK(coat.carried() == g.c);
    }
}

TEST_CASE("build mode: a builder takes no items: a gift stays with the giver, gold arrives")
{
    for (const bool empty_hand : {false, true}) {
        INFO("empty hand ", empty_hand);
        BuildingGod g;
        Character bob = make_npc({.name = "Bob", .x = ARENA_X + 1});
        Item gift = carry_item(bob, Carried::hand, 0, {.name = "gift"});

        if (empty_hand) {
            g.c.hand().clear();
        }
        for (int n = 30; n < MAXINV; n++) { /* free slots, as #build with a high template number leaves them */
            g.c->item[n] = 0;
        }
        const auto before = g.held();

        bob.give_held_to(g.c);
        CHECK(bob.hand().holds(gift));
        CHECK(gift.carried() == bob);
        CHECK_FALSE(g.c.take(gift)); /* whoever else hands over an item (NPC rewards) */
        CHECK(g.held() == before);

        const int gold = g.c->gold;
        bob.hand().hold_money(500); /* gold is no item */
        bob.give_held_to(g.c);
        CHECK(g.c->gold == gold + 500);
        CHECK(bob.hand().empty());
    }
}

TEST_CASE("build mode: an area reaching past the map builds only its part on the map")
{
    /* the area's corners come from the client (0..65535); the drop loop
       went over all of it, one refused off-map tile at a time: about 4e9
       calls in one tick for this one */
    BuildingGod g;
    int marked = 0;

    g.c.hand().hold_marker(0x40000000 | MF_NOMONST); /* a map flag */
    g.c->misc_action = DR_AREABUILD1;
    g.me.send(ask_drop(MAPX - 3, MAPY - 3)); /* the area's first corner */
    REQUIRE(g.c->misc_action == DR_AREABUILD2);
    g.me.send(ask_drop(65535, 65535)); /* the other, far off the map */
    for (int m = 0; m < MAPX * MAPY; m++) {
        marked += Tile(m).has(MF_NOMONST);
    }
    CHECK(marked == 9);
    CHECK(Tile::at(MAPX - 3, MAPY - 3).has(MF_NOMONST));
    CHECK(Tile::at(MAPX - 1, MAPY - 1).has(MF_NOMONST));
    CHECK(g.c->misc_action == DR_AREABUILD1);
}

/* a template marker is a plain number, often a real item's: the trash can and
   the shrine take what the hand holds, and must not take that item */
TEST_CASE("build mode: a template marker in the hand is no item to throw away or offer")
{
    for (int driver : {IDR_TRASHCAN, IDR_SHRINE}) {
        INFO("driver ", driver);
        BuildingGod g;
        Item other = make_item({.name = "gem", .value = 500, .x = ARENA_X + 2, .y = ARENA_Y}); /* the marker's number */
        Item can = make_item({.name = "can", .flags = IF_USE, .driver = driver, .x = ARENA_X + 1, .y = ARENA_Y});

        g.c.hand().hold_marker(other.nr());
        const int luck = g.c->luck;
        item_kind(driver).use(g.c, can);
        CHECK(other->used == USE_ACTIVE);
        CHECK(other->value == 500u);
        CHECK(Tile::at(ARENA_X + 2, ARENA_Y).item() == other);
        CHECK(g.c->citem == (unsigned)other.nr());
        CHECK(g.c->luck == luck);
        CHECK_FALSE(has(all_told(g.me.ear), "disposed"));
    }
}

namespace {

constexpr unsigned FLAG_PICK = 0x40000000, SPRITE_PICK = 0x20000000;

/* what a god's backpack holds in build mode x */
std::vector<unsigned> picks(Character god, int x)
{
    god_build(god, x);
    REQUIRE(god.is_building());
    return {god->item, god->item + MAXINV};
}

/* first, first + 1, ...: n of them */
std::vector<unsigned> run_of(unsigned first, int n)
{
    std::vector<unsigned> v;

    for (int i = 0; i < n; i++) {
        v.push_back(first + (unsigned)i);
    }
    return v;
}

} // namespace

TEST_CASE("build mode: each mode's own flags, sprites and templates come first in the backpack, then things to build")
{
    BlankWorld w;
    Character god = make_player({.name = "Zeus", .flags = CF_GOD});

    for (int temp = 1; temp < 1200; temp++) { /* all of them things to build */
        define_item_template(temp, {.name = "wall", .flags = 0});
    }
    /* mode 0 starts and ends it: flags, then grounds, and no room for more */
    std::vector<unsigned> held = picks(god, 0);
    CHECK(held[0] == (FLAG_PICK | MF_MOVEBLOCK));
    int flags = 0, sprites = 0;
    for (unsigned pick : held) {
        flags += (pick & FLAG_PICK) != 0;
        sprites += (pick & SPRITE_PICK) != 0;
    }
    CHECK(flags + sprites >= 35);
    for (int n = flags + sprites; n < MAXINV; n++) {
        CHECK(held[(size_t)n] == (unsigned)(n - flags - sprites + 1)); /* what is left, from template 1 on */
    }

    const struct {
        int mode;
        std::vector<unsigned> own;
    } rows[] = {{1, run_of(SPRITE_PICK | 520, 22)},
                {4, run_of(SPRITE_PICK | 170, 6)},
                {5, {}},
                {701, run_of(SPRITE_PICK | 16430, 40)},
                {1000, [] {
                     std::vector<unsigned> v = {FLAG_PICK | MF_INDOORS, SPRITE_PICK | 1014, SPRITE_PICK | 704};
                     for (unsigned temp : run_of(508, 12)) {
                         v.push_back(temp);
                     }
                     v.push_back(522);
                     return v;
                 }()}};
    for (const auto &r : rows) {
        INFO("mode ", r.mode);
        std::vector<unsigned> want = r.own;
        for (unsigned temp = (unsigned)r.mode; want.size() < (size_t)MAXINV; temp++) {
            want.push_back(temp); /* the rest: the templates from the mode's number on */
        }
        CHECK(picks(god, r.mode) == want);
    }
    CHECK(picks(god, -4) == run_of(1, 40)); /* no mode: from the first */
}

TEST_CASE("build mode: what can be taken, fallen rock and walls that do not grow again are not offered to build")
{
    BlankWorld w;
    Character god = make_player({.name = "Zeus", .flags = CF_GOD});

    define_item_template(20, {.name = "wall", .flags = 0});
    define_item_template(21, {.name = "sword", .flags = IF_TAKE});
    define_item_template(22, {.name = "rubble", .flags = 0, .driver = IDR_STONEPILE});
    define_item_template(23, {.name = "rock", .flags = 0, .driver = IDR_MINEWALL});
    define_item_template(24, {.name = "growing rock", .flags = 0, .driver = IDR_MINEWALL});
    game().world.item_templates[24].data[IDD_MINE_REBUILD] = 1;
    define_item_template(FIXTURE_ITEM_TEMPLATE, {.name = "last", .flags = 0});
    std::vector<unsigned> held = picks(god, 20);
    held.resize(3);
    CHECK(held == std::vector<unsigned>{20, 24, FIXTURE_ITEM_TEMPLATE}); /* nor numbers without a template */
}

TEST_CASE("building a pentagram: it gets the next number and the level a god has set")
{
    constexpr int PENTAGRAM = 100, WALL = 101;
    BlankWorld w;
    Speaker god({.name = "Zeus", .flags = CF_GOD}), other({.name = "Bob", .x = ARENA_X + 2}, MAXPLAYER - 2);
    int x = ARENA_X - 6;
    auto drop = [&](int temp) {
        all_told(god.ear);
        game().builder.drop(++x, ARENA_Y + 1, temp);
        return Tile::at(x, ARENA_Y + 1).item();
    };

    define_item_template(PENTAGRAM, {.name = "pentagram", .flags = IF_USE, .driver = IDR_PENTAGRAM});
    define_item_template(WALL, {.name = "wall", .flags = IF_USE});
    Item first = drop(PENTAGRAM);
    REQUIRE(first);
    CHECK(PentagramData(first).number() == 1u);
    CHECK(PentagramData(first).level() == 21u);
    CHECK(first->temp == PENTAGRAM);
    CHECK(first->own == (own_slot(IDD_PENTA_NUMBER) | own_slot(IDD_PENTA_LEVEL)));
    CHECK(has(all_told(god.ear), "Respawn point 1, Level 21."));
    PentagramData(first).set_number(7);
    CHECK(drop(WALL)->temp == WALL); /* any other thing is just what it is */

    unsigned number = 7;
    const struct {
        const char *said;
        unsigned level;
    } rows[] = {{"diffi 5", 5}, {"diffi 120", 120}, {"diffi 7x", 7}, {"diffi", 0}, {"diffi 9", 9}, {"diffi -3", 0}};
    for (const auto &r : rows) {
        INFO("#", r.said);
        god.say(r.said);
        Item it = drop(PENTAGRAM);
        REQUIRE(it);
        CHECK(PentagramData(it).number() == ++number);
        CHECK(PentagramData(it).level() == r.level);
    }
    god.say("diffi 5");
    other.say("diffi 9"); /* only gods */
    CHECK(PentagramData(drop(PENTAGRAM)).level() == 5u);
}

TEST_CASE("building a lamp: it lights the place with what it gives as it is, on or off, until it is taken away")
{
    constexpr int LAMP = 100;
    BlankWorld w;
    const int x = ARENA_X + 3, y = ARENA_Y;
    const int dark = Tile::at(x, y)->light;

    define_item_template(LAMP, {.name = "lamp", .flags = IF_USE});
    struct item &lamp = game().world.item_templates[LAMP];
    lamp.light[0] = 20;
    lamp.light[1] = 70;
    for (int on : {0, 1}) {
        INFO("it is ", on ? "on" : "off");
        lamp.active = (unsigned)on;
        game().builder.drop(x, y, LAMP);
        REQUIRE(Tile::at(x, y).item());
        CHECK(Tile::at(x, y)->light == dark + (on ? 70 : 20));
        game().builder.remove(x, y);
        CHECK_FALSE(Tile::at(x, y).item());
        CHECK(Tile::at(x, y)->light == dark);
    }
}

TEST_CASE("building a wall: only a picture on the tile, which blocks as it does; not where a thing lies")
{
    constexpr int WALL = 100, FENCE = 101, CHAIR = 102;
    BlankWorld w;
    const int x = ARENA_X + 3, y = ARENA_Y;
    Tile t = Tile::at(x, y);

    define_item_template(WALL, {.name = "wall", .flags = IF_MOVEBLOCK | IF_SIGHTBLOCK, .sprite = 500});
    define_item_template(FENCE, {.name = "fence", .flags = IF_MOVEBLOCK, .sprite = 501});
    define_item_template(CHAIR, {.name = "chair", .flags = IF_LOOK, .sprite = 502});
    game().builder.drop(x, y, FENCE);
    CHECK(t->fsprite == 501);
    CHECK(t.has(MF_MOVEBLOCK));
    CHECK_FALSE(t.has(MF_SIGHTBLOCK));
    CHECK_FALSE(t.item());
    game().builder.drop(x, y, WALL);
    CHECK(t->fsprite == 500);
    CHECK(t.has(MF_SIGHTBLOCK));
    game().builder.drop(x, y, CHAIR); /* a thing takes the picture's place */
    CHECK(t->fsprite == 0);
    REQUIRE(t.item());
    CHECK(t.item()->temp == CHAIR);
    game().builder.drop(x, y, WALL); /* the tile is taken */
    CHECK(t->fsprite == 0);
    CHECK(t.item()->temp == CHAIR);
    game().builder.remove(x, y);
    CHECK_FALSE(t.item());
    CHECK_FALSE(t.has(MF_MOVEBLOCK | MF_SIGHTBLOCK));
}

TEST_CASE("building on a table: a thing goes onto it, a wall takes its place")
{
    constexpr int WALL = 100, CUP = 101;
    BlankWorld w;
    const int x = ARENA_X + 3, y = ARENA_Y;
    Tile t = Tile::at(x, y);

    define_item_template(WALL, {.name = "wall", .flags = IF_MOVEBLOCK, .sprite = 500});
    define_item_template(CUP, {.name = "cup", .flags = IF_TAKE, .sprite = 502});
    t->fsprite = 1242;
    t->flags |= MF_MOVEBLOCK | MF_SURFACE;
    game().builder.drop(x, y, CUP);
    CHECK(t->fsprite == 1242);
    REQUIRE(t.item());
    CHECK(t.item()->temp == CUP);
    t->it = 0;
    game().builder.drop(x, y, WALL);
    CHECK(t->fsprite == 500);
}

TEST_CASE("building: on the outermost tiles too, and beyond the map nothing")
{
    constexpr int WALL = 100;
    BlankWorld w;

    define_item_template(WALL, {.name = "wall", .flags = 0, .sprite = 500});
    for (auto [x, y] : {std::pair{0, 0}, {0, 5}, {5, 0}, {MAPX - 1, MAPY - 1}}) {
        INFO("at ", x, ",", y);
        game().builder.drop(x, y, WALL);
        CHECK(Tile::at(x, y)->fsprite == 500);
        game().builder.drop(x, y, (int)(FLAG_PICK | MF_INDOORS));
        CHECK(Tile::at(x, y).has(MF_INDOORS));
        game().builder.drop(x, y, (int)(FLAG_PICK | MF_INDOORS)); /* again: taken away */
        CHECK_FALSE(Tile::at(x, y).has(MF_INDOORS));
        game().builder.remove(x, y);
        CHECK(Tile::at(x, y)->fsprite == 0);
    }
    /* (MAPX, 5) would be the number of the tile (0, 6), and (-1, 5) that of the last one in row 4 */
    Tile::at(0, 7)->fsprite = Tile::at(MAPX - 1, 4)->fsprite = 77;
    for (auto [x, y] : {std::pair{MAPX, 5}, {MAPX, 6}, {-1, 5}, {5, -1}, {5, MAPY}}) {
        INFO("at ", x, ",", y);
        game().builder.drop(x, y, WALL);
        game().builder.drop(x, y, (int)(FLAG_PICK | MF_INDOORS));
        game().builder.remove(x, y);
    }
    CHECK(Tile::at(0, 6)->fsprite == 0);
    CHECK(Tile::at(0, 7)->fsprite == 77);
    CHECK(Tile::at(MAPX - 1, 4)->fsprite == 77);
    CHECK_FALSE(Tile::at(0, 6).has(MF_INDOORS));
    CHECK_FALSE(Tile::at(MAPX - 1, 4).has(MF_INDOORS));
}
