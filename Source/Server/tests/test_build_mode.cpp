/*
 * Build mode (#build, god.cpp): in it a god's inventory and hand hold
 * markers (map flags, sprites) and template numbers, not items. Code
 * that would take them for item numbers is kept away from them: a death
 * ends build mode first, the shop and depot commands are ignored, and a
 * turn shows a tile's values only for a tile on the map.
 */
#include "testutil.h"

#include <string.h>

#include <string>

#include "core/server.h"
#include "core/funcs.h"
#include "net/protocol.h"
#include "app/game.h"

#include "characterize.h"

void plr_cmd(int nr);

namespace {

/* Litan standing on the map in build mode, with one real item put away */
int builder(int item)
{
    const int litan = 1344;
    stand(litan, 500, 500);
    struct character &me = world.chars[litan];
    me.data[CHD_COMPANION] = 0;
    memset(me.item, 0, sizeof(me.item));
    Rng r(1);
    craft_item(item, r, 10, IF_TAKE);
    world.items[item].carried = litan;
    me.item[3] = item;
    me.citem = 0;
    god_build(litan, 0); /* starts build mode with the map flag markers */
    REQUIRE(Character(litan).is_building());
    REQUIRE(v(me.item[3]) != (unsigned)item);
    me.citem = me.item[0];
    bool marker = me.citem & 0x40000000;
    REQUIRE(marker);
    return litan;
}

void send(Listener &ear, unsigned char cmd, int a, int b)
{
    memset(ear.c.inbuf, 0, 16);
    ear.c.inbuf[0] = cmd;
    put_u16(ear.c.inbuf + 1, (unsigned short)a);
    put_u16(ear.c.inbuf + 3, (unsigned short)b);
    plr_cmd(ear.nr);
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
