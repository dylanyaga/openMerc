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
#include "testutil.h"

#include <string.h>

#include <string>
#include <vector>

#include "core/server.h"
#include "game/characters/character_rules.h"
#include "Common/packet.h"
#include "app/game.h"

#include "command_speaker.h"
#include "game/items/item_data.h"
#include "game/god/god.h"
#include "game/items/kinds/item_kind.h"
#include "Common/legacy_codes.h"

namespace {

/* Tomtane standing on the map in build mode, with one real item put away */
int builder(int item)
{
    const int litan = 1352;
    for (int y = 490; y <= 510; y++) { /* light to see by */
        for (int x = 490; x <= 510; x++) {
            world.map[x + y * MAPX].light = 200;
        }
    }
    stand(litan, 500, 500);
    struct character &me = world.chars[litan];
    me.player.companion = 0;
    memset(me.item, 0, sizeof(me.item));
    Rng r(1);
    craft_item(item, r, 10, IF_TAKE);
    world.items[item].carried = litan;
    me.item[3] = item;
    me.citem = 0;
    god_build(Character(litan), 0); /* starts build mode with the map flag markers */
    REQUIRE(Character(litan).is_building());
    REQUIRE(v(me.item[3]) != (unsigned)item);
    me.citem = me.item[0];
    bool marker = me.citem & 0x40000000;
    REQUIRE(marker);
    return litan;
}

void lift_builder(int cn)
{
    int m = world.chars[cn].x + world.chars[cn].y * MAPX;
    if (world.map[m].ch == (unsigned)cn) {
        world.map[m].ch = 0;
    }
}

void send(Listener &ear, unsigned char cmd, int a, int b)
{
    memset(ear.c.inbuf, 0, 16);
    ear.c.inbuf[0] = cmd;
    put_u16(ear.c.inbuf + 1, (unsigned short)a);
    put_u16(ear.c.inbuf + 3, (unsigned short)b);
    run_legacy_packet(ear.c);
}

} // namespace

TEST_CASE("build mode: dying ends it first; the god's items come back")
{
    OpenWorld w;
    game().item_pool.init();
    ensure_see_map();
    const int item = STATS_ITEM1 + 1;
    int cn = builder(item);
    world.chars[cn].a_hp = 0;

    Character(cn).die(Character());

    CHECK_FALSE(Character(cn).is_building());
    int body = 0;
    for (int co = 1; co < MAXCHARS; co++) {
        if (co != cn && world.chars[co].used != USE_EMPTY && (world.chars[co].flags & CF_BODY) &&
            world.chars[co].corpse.owner == cn) {
            body = co;
        }
    }
    REQUIRE(body);
    /* the item went to the grave or stayed with him, like any item */
    bool with_him = world.chars[cn].item[3] == (unsigned)item && world.items[item].carried == (unsigned)cn;
    bool in_grave = world.chars[body].item[3] == (unsigned)item && world.items[item].carried == (unsigned)body;
    CHECK(with_him != in_grave);
    for (int who : {cn, body}) {
        for (int n = 0; n < 40; n++) {
            unsigned in = world.chars[who].item[n];
            INFO("char ", who, " slot ", n);
            bool empty_or_his = in == 0 || in == (unsigned)item;
            CHECK(empty_or_his);
        }
        CHECK(v(world.chars[who].citem) == 0u);
    }
}

namespace {

/* a builder leaves build mode through leave(cn): his item is back in its
   slot, the hand is empty and the item holder is gone */
template <typename F> void ends_build_mode(F leave)
{
    OpenWorld w;
    game().item_pool.init();
    ensure_see_map();
    const int item = STATS_ITEM1 + 1;
    int cn = builder(item);
    int holder = world.chars[cn].player.companion;
    REQUIRE(holder);

    capture_stderr([&] { leave(cn); });

    CHECK_FALSE(Character(cn).is_building());
    CHECK(v(world.chars[cn].item[3]) == (unsigned)item);
    CHECK(v(world.items[item].carried) == (unsigned)cn);
    CHECK(v(world.chars[cn].citem) == 0u);
    CHECK(v(world.chars[cn].player.companion) == 0);
    CHECK(v(world.chars[holder].used) == (unsigned)USE_EMPTY);
    for (int n = 0; n < MAXINV; n++) {
        if (n != 3) {
            INFO("slot ", n);
            CHECK(v(world.chars[cn].item[n]) == 0u);
        }
    }
}

} // namespace

TEST_CASE("build mode: stepping onto a tavern tile ends it first")
{
    ends_build_mode([](int cn) {
        lift_builder(cn);
        world.map[501 + 500 * MAPX].flags |= MF_TAVERN;
        world.chars[cn].x = 501;
        game().map.place(Character(cn));
        CHECK(v(world.chars[cn].tavern_x) == 501);
    });
}

TEST_CASE("build mode: #tavern ends it first")
{
    ends_build_mode([](int cn) {
        god_tavern(Character(cn));
        CHECK(v(world.chars[cn].tavern_x) == 500);
    });
}

TEST_CASE("build mode: logging out ends it")
{
    ends_build_mode([](int cn) {
        game().login.log_out(Character(cn), world.chars[cn].connection, LO_TAVERN);
        CHECK(v(world.chars[cn].used) == (unsigned)USE_NONACTIVE);
    });
}

TEST_CASE("build mode: leaving it outside build mode changes nothing")
{
    OpenWorld w;
    const int litan = 1352;
    stand(litan, 500, 500);
    world.chars[litan].player.companion = 2; /* a holder-like link stays */
    struct character before = world.chars[litan];
    struct character holder = world.chars[2];

    Character(litan).leave_build_mode();

    CHECK(memcmp(&before, &world.chars[litan], sizeof(before)) == 0);
    CHECK(memcmp(&holder, &world.chars[2], sizeof(holder)) == 0);
}

TEST_CASE("build mode: the shop and depot commands are ignored")
{
    OpenWorld w;
    game().item_pool.init();
    ensure_see_map();
    int cn = builder(STATS_ITEM1 + 1);
    int merchant = 0;
    for (int co = 1; co < MAXCHARS && !merchant; co++) {
        if (world.chars[co].used == USE_ACTIVE && (world.chars[co].flags & CF_MERCHANT)) {
            merchant = co;
        }
    }
    REQUIRE(merchant);
    move_next_to(merchant, cn);
    world.map[world.chars[cn].x + world.chars[cn].y * MAPX].flags |= MF_BANK;

    Listener ear(MAXPLAYER - 1);
    ear.attach(cn);
    ear.c.state = LoginState::normal;
    const struct character me = world.chars[cn], keeper = world.chars[merchant];
    for (int nr : {0, 5, 39, 60, 61, 62, 100}) {
        send(ear, CL_CMD_SHOP, merchant, nr);
        send(ear, CL_CMD_SHOP, cn | 0x8000, nr);
    }
    CHECK(memcmp(&me, &world.chars[cn], sizeof(me)) == 0);
    CHECK(memcmp(&keeper, &world.chars[merchant], sizeof(keeper)) == 0);
    CHECK(all_told(ear).empty());
}

TEST_CASE("build mode: a turn shows the tile's values only for a tile on the map")
{
    BlankWorld w;
    game().item_pool.init();
    ensure_see_map();
    int cn = builder(STATS_ITEM1 + 1);
    Listener ear(MAXPLAYER - 1);
    ear.attach(cn);
    ear.c.state = LoginState::normal;

    send(ear, CL_CMD_TURN, 501, 502);
    CHECK(all_told(ear).find("x=501, y=502") != std::string::npos);
    CHECK(v(world.chars[cn].misc_action) == DR_TURN);

    for (auto [x, y] : {std::pair{65535, 65535}, {MAPX, 10}, {10, MAPY}, {MAPX - 1, MAPY}}) {
        world.chars[cn].misc_action = 0;
        send(ear, CL_CMD_TURN, x, y);
        INFO(x, ",", y);
        CHECK(all_told(ear).find("x=") == std::string::npos);
        CHECK(v(world.chars[cn].misc_action) == DR_TURN); /* he still turns */
        CHECK(v(world.chars[cn].misc_target1) == (unsigned)x);
    }
}

/* giving would take the marker for an item; using looks at the hand only through
   c.hand().item(), which a marker never passes as a sane item (pinned here too) */
TEST_CASE("build mode: giving or using with a marker in the hand does nothing")
{
    for (unsigned char cmd : {CL_CMD_GIVE, CL_CMD_USE}) {
        OpenWorld w;
        game().item_pool.init();
        ensure_see_map();
        int cn = builder(STATS_ITEM1 + 1);
        int co = 0;
        for (int c2 = 1; c2 < MAXCHARS && !co; c2++) {
            if (world.chars[c2].used == USE_ACTIVE && !(world.chars[c2].flags & (CF_PLAYER | CF_BODY)) &&
                world.chars[c2].temp != CT_COMPANION) {
                co = c2;
            }
        }
        REQUIRE(co);
        move_next_to(co, cn);
        int m = world.chars[co].x + world.chars[co].y * MAPX;
        if (cmd == CL_CMD_USE) { /* a locked door to use, the god next to it */
            int door = 0;
            for (int in = 1; in < MAXITEM && !door; in++) {
                unsigned key = world.items[in].data[IDD_DOOR_KEY]; /* a key door: it looks at the hand */
                if (world.items[in].used == USE_ACTIVE && world.items[in].driver == IDR_DOOR &&
                    !world.items[in].carried && world.items[in].x > 20 && world.items[in].y > 20 && key &&
                    key < DOOR_KEY_SPECIAL) {
                    door = in;
                }
            }
            REQUIRE(door);
            int dx = world.items[door].x, dy = world.items[door].y;
            for (int y = dy - 6; y <= dy + 6; y++) {
                for (int x = dx - 6; x <= dx + 6; x++) {
                    world.map[x + y * MAPX].light = 200;
                }
            }
            lift_builder(cn);
            stand(cn, dx, dy + 1);
            m = dx + dy * MAPX;
        }
        Listener ear(MAXPLAYER - 1);
        ear.attach(cn);
        ear.c.state = LoginState::normal;
        unsigned held = world.chars[cn].citem;
        if (cmd == CL_CMD_GIVE) {
            memset(ear.c.inbuf, 0, 16);
            ear.c.inbuf[0] = cmd;
            put_u32(ear.c.inbuf + 1, (unsigned)co);
            run_legacy_packet(ear.c);
        } else {
            send(ear, cmd, m % MAPX, m / MAPX);
        }
        for (int t = 0; t < 60; t++) { /* the tick carries the action out */
            Character(cn).act();
            Character(cn).regenerate();
            world.globals->ticker++;
        }
        INFO("command ", (int)cmd);
        CHECK(v(world.chars[cn].citem) == held);
        ear.c.tptr = 0;
    }
}

TEST_CASE("build mode: swapping the hand with a worn slot is ignored")
{
    BlankWorld w;
    game().item_pool.init();
    ensure_see_map();
    int cn = builder(STATS_ITEM1 + 1);
    Rng r(2);
    craft_item(STATS_ITEM1 + 2, r, 10, IF_TAKE | IF_ARMOR);
    world.items[STATS_ITEM1 + 2].carried = cn;
    world.chars[cn].worn[WN_BODY] = STATS_ITEM1 + 2;
    Listener ear(MAXPLAYER - 1);
    ear.attach(cn);
    ear.c.state = LoginState::normal;
    const struct character me = world.chars[cn];
    for (int slot : {0, WN_BODY, 19}) {
        memset(ear.c.inbuf, 0, 16);
        ear.c.inbuf[0] = CL_CMD_INV;
        put_u32(ear.c.inbuf + 1, 1);
        put_u32(ear.c.inbuf + 5, (unsigned)slot);
        run_legacy_packet(ear.c);
    }
    world.chars[cn].citem = 0; /* with an empty hand, too: the worn item would be lost in the build hand */
    const struct character empty = world.chars[cn];
    memset(ear.c.inbuf, 0, 16);
    ear.c.inbuf[0] = CL_CMD_INV;
    put_u32(ear.c.inbuf + 1, 1);
    put_u32(ear.c.inbuf + 5, WN_BODY);
    run_legacy_packet(ear.c);
    CHECK(memcmp(&empty, &world.chars[cn], sizeof(empty)) == 0);
    world.chars[cn].citem = me.citem;
    CHECK(memcmp(&me, &world.chars[cn], sizeof(me)) == 0);
    ear.c.tptr = 0;
}

TEST_CASE("build mode: a builder takes no items: a gift stays with the giver, gold arrives")
{
    for (bool empty_hand : {false, true}) {
        BlankWorld w;
        game().item_pool.init();
        ensure_see_map();
        int cn = builder(STATS_ITEM1 + 1);
        if (empty_hand) {
            world.chars[cn].citem = 0;
        }
        /* free inventory slots, as #build with a high template number leaves them */
        for (int n = 30; n < 40; n++) {
            world.chars[cn].item[n] = 0;
        }
        int co = first_npc();
        struct character &giver = world.chars[co];
        Rng r(2);
        int gift = STATS_ITEM1 + 2;
        craft_item(gift, r, 10, IF_TAKE);
        world.items[gift].carried = co;
        giver.citem = gift;

        unsigned held = world.chars[cn].citem;
        unsigned items[40];
        memcpy(items, world.chars[cn].item, sizeof(items));

        INFO("empty hand ", empty_hand);
        Character(co).give_held_to(Character(cn));
        CHECK(v(giver.citem) == (unsigned)gift);
        CHECK(v(world.items[gift].carried) == (unsigned)co);
        CHECK(v(world.chars[cn].citem) == held);
        CHECK(memcmp(items, world.chars[cn].item, sizeof(items)) == 0);

        /* anything else that hands over an item (NPC rewards) */
        CHECK_FALSE(Character(cn).take(Item(gift)));
        CHECK(memcmp(items, world.chars[cn].item, sizeof(items)) == 0);

        /* gold is no item: it arrives */
        int gold = world.chars[cn].gold;
        giver.citem = 0x80000000 | 500;
        Character(co).give_held_to(Character(cn));
        CHECK(v(world.chars[cn].gold) == gold + 500);
        CHECK(v(giver.citem) == 0u);
    }
}

TEST_CASE("build mode: an area reaching past the map builds only its part on the map")
{
    /* the area's corners come from the client (0..65535); the drop loop
       went over all of it, one refused off-map tile at a time: about 4e9
       calls in one tick for this one */
    BlankWorld w;
    game().item_pool.init();
    ensure_see_map();
    int cn = builder(STATS_ITEM1 + 1);
    Listener ear(MAXPLAYER - 1);
    ear.attach(cn);
    ear.c.state = LoginState::normal;
    world.chars[cn].citem = 0x40000000 | MF_NOMONST; /* a map flag marker */
    for (int y = MAPY - 3; y < MAPY; y++) {
        for (int x = MAPX - 3; x < MAPX; x++) {
            world.map[x + y * MAPX].flags &= ~MF_NOMONST;
        }
    }
    world.chars[cn].misc_action = DR_AREABUILD1;
    send(ear, CL_CMD_DROP, MAPX - 3, MAPY - 3); /* the area's first corner */
    REQUIRE(v(world.chars[cn].misc_action) == DR_AREABUILD2);
    send(ear, CL_CMD_DROP, 65535, 65535); /* the other, far off the map */
    int marked = 0;
    for (int y = MAPY - 3; y < MAPY; y++) {
        for (int x = MAPX - 3; x < MAPX; x++) {
            marked += (world.map[x + y * MAPX].flags & MF_NOMONST) != 0;
        }
    }
    CHECK(marked == 9);
    CHECK(v(world.chars[cn].misc_action) == DR_AREABUILD1);
}

/* the first item template with this driver */
static int templates_with_driver(int driver)
{
    for (int n = 1; n < MAXTITEM; n++) {
        if (world.item_templates[n].used && world.item_templates[n].driver == (unsigned)driver) {
            return n;
        }
    }
    return 0;
}

/* a template marker is a plain number, often a real item's: the trash can and
   the shrine take what the hand holds, and must not take that item */
TEST_CASE("build mode: a template marker in the hand is no item to throw away or offer")
{
    for (int driver : {IDR_TRASHCAN, IDR_SHRINE}) {
        OpenWorld w;
        game().item_pool.init();
        ensure_see_map();
        int cn = builder(STATS_ITEM1 + 1);
        Rng r(3);
        const int other = STATS_ITEM1 + 2; /* someone's item, whose number is the marker */
        craft_item(other, r, 10, IF_TAKE);
        world.items[other].value = 500;
        const struct item before = world.items[other];
        world.chars[cn].citem = other;
        Item can = Item::create(templates_with_driver(driver));
        REQUIRE(can);
        int luck = world.chars[cn].luck;
        Listener ear(MAXPLAYER - 1);
        ear.attach(cn);
        ear.c.state = LoginState::normal;

        item_kind(driver).use(Character(cn), can);

        INFO("driver ", driver);
        CHECK(memcmp(&before, &world.items[other], sizeof(before)) == 0);
        CHECK(v(world.chars[cn].citem) == (unsigned)other);
        CHECK(int(world.chars[cn].luck) == luck);
        std::string said = all_told(ear);
        CHECK(said.find("disposed") == std::string::npos);
        ear.c.tptr = 0;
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
    CHECK(first->temp == 0); /* #reset leaves it alone */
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
