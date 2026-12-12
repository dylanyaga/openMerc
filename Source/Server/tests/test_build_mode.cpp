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

#include "core/server.h"
#include "game/characters/character_rules.h"
#include "Common/packet.h"
#include "app/game.h"

#include "characterize.h"
#include "game/god/god.h"
#include "game/items/kinds/item_kind.h"

namespace {

/* Litan standing on the map in build mode, with one real item put away */
int builder(int item)
{
    const int litan = 1344;
    for (int y = 490; y <= 510; y++) { /* light to see by */
        for (int x = 490; x <= 510; x++) {
            world.map[x + y * MAPX].light = 200;
        }
    }
    stand(litan, 500, 500);
    struct character &me = world.chars[litan];
    me.data[CHD_COMPANION] = 0;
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
    game().client_commands.run(ear.c);
}

std::string told(Listener &ear)
{
    std::string s;
    for (int i = 0; i < ear.c.tptr; i++) {
        if (ear.c.tbuf[i] >= 32 && ear.c.tbuf[i] < 127) {
            s += (char)ear.c.tbuf[i];
        }
    }
    ear.c.tptr = 0;
    return s;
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
            world.chars[co].data[CHD_CORPSEOWNER] == cn) {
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
    int holder = world.chars[cn].data[CHD_COMPANION];
    REQUIRE(holder);

    capture_stderr([&] { leave(cn); });

    CHECK_FALSE(Character(cn).is_building());
    CHECK(v(world.chars[cn].item[3]) == (unsigned)item);
    CHECK(v(world.items[item].carried) == (unsigned)cn);
    CHECK(v(world.chars[cn].citem) == 0u);
    CHECK(v(world.chars[cn].data[CHD_COMPANION]) == 0);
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
        game().login.log_out(Character(cn), world.chars[cn].player, LO_TAVERN);
        CHECK(v(world.chars[cn].used) == (unsigned)USE_NONACTIVE);
    });
}

TEST_CASE("build mode: leaving it outside build mode changes nothing")
{
    OpenWorld w;
    const int litan = 1344;
    stand(litan, 500, 500);
    world.chars[litan].data[CHD_COMPANION] = 2; /* a holder-like link stays */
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
    CHECK(told(ear).empty());
}

TEST_CASE("build mode: a turn shows the tile's values only for a tile on the map")
{
    OpenWorld w;
    game().item_pool.init();
    ensure_see_map();
    int cn = builder(STATS_ITEM1 + 1);
    Listener ear(MAXPLAYER - 1);
    ear.attach(cn);
    ear.c.state = LoginState::normal;

    send(ear, CL_CMD_TURN, 501, 502);
    CHECK(told(ear).find("x=501, y=502") != std::string::npos);
    CHECK(v(world.chars[cn].misc_action) == DR_TURN);

    for (auto [x, y] : {std::pair{65535, 65535}, {MAPX, 10}, {10, MAPY}, {MAPX - 1, MAPY}}) {
        world.chars[cn].misc_action = 0;
        send(ear, CL_CMD_TURN, x, y);
        INFO(x, ",", y);
        CHECK(told(ear).find("x=") == std::string::npos);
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
            game().client_commands.run(ear.c);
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
    OpenWorld w;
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
        game().client_commands.run(ear.c);
    }
    world.chars[cn].citem = 0; /* with an empty hand, too: the worn item would be lost in the build hand */
    const struct character empty = world.chars[cn];
    memset(ear.c.inbuf, 0, 16);
    ear.c.inbuf[0] = CL_CMD_INV;
    put_u32(ear.c.inbuf + 1, 1);
    put_u32(ear.c.inbuf + 5, WN_BODY);
    game().client_commands.run(ear.c);
    CHECK(memcmp(&empty, &world.chars[cn], sizeof(empty)) == 0);
    world.chars[cn].citem = me.citem;
    CHECK(memcmp(&me, &world.chars[cn], sizeof(me)) == 0);
    ear.c.tptr = 0;
}

TEST_CASE("build mode: a builder takes no items: a gift stays with the giver, gold arrives")
{
    for (bool empty_hand : {false, true}) {
        OpenWorld w;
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
    OpenWorld w;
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
        std::string said = told(ear);
        CHECK(said.find("disposed") == std::string::npos);
        ear.c.tptr = 0;
    }
}

TEST_CASE("build mode: what the builder's inventory holds in each build mode")
{
    OpenWorld w;
    game().item_pool.init();
    ensure_see_map();
    const int litan = builder(STATS_ITEM1 + 1);
    Digest d;
    int nonempty = 0;
    for (int x : {0,   1,   2,   3,   4,   5,   6,    331,  332,  699,  700,  701,  702,  703,  704,
                  705, 706, 819, 900, 901, 999, 1000, 1001, 1002, 1003, 1004, 1140, 1141, 3000, -4}) {
        if (x == 0) { /* from build mode 0 stops it: start afresh */
            Character(litan).leave_build_mode();
        }
        god_build(Character(litan), x);
        REQUIRE(Character(litan).is_building());
        d.add(x);
        for (int i = 0; i < MAXINV; i++) {
            d.add(v(world.chars[litan].item[i]));
            nonempty += world.chars[litan].item[i] != 0;
        }
    }
    CHECK(nonempty > 600);
    CHECK(d.h == 7288802281377445338ULL);
}
