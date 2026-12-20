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
 * Characterisation test for what a client is shown (game/session/view_sync.cpp,
 * was tick.cpp): the map view a connection gets (ViewSync::update, both
 * the complete and the speed saving variant, clear_all when the mode
 * changes) and the changes sent to it (send_changes: the character's values, inventory, spells, the
 * held item or money, scrolling, light runs and the tile diffs). Two
 * players watch while tiles around them change (light, flags, sprites,
 * items, characters), they walk, jump and stand at the map's edge, and
 * their own values change. Everything sent and every view is folded into
 * a digest. Recorded on the code before it moved into classes; see
 * test_characterize.cpp for the idea.
 */
#include "testutil.h"

#include <stdlib.h>
#include <string.h>

#include <vector>

#include "core/server.h"
#include "net/connection.h"
#include "app/game.h"
#include "app/app.h"

#include "characterize.h"

namespace {

void lift(int cn)
{
    int m = world.chars[cn].x + world.chars[cn].y * MAPX;
    if (m >= 0 && m < MAPX * MAPY && world.map[m].ch == (unsigned)cn) {
        world.map[m].ch = 0;
    }
}

void reset_view(Connection &c)
{
    memset(&c.cpl, 0, sizeof(c.cpl));
    memset(c.cmap, 0, sizeof(c.cmap));
    memset(c.smap, 0, sizeof(c.smap));
    memset(c.xmap, 0, sizeof(c.xmap));
    memset(c.visi, 0, sizeof(c.visi));
    c.vx = c.vy = 0;
    c.state = LoginState::normal;
}

const unsigned long long item_flags[] = {IF_TAKE, IF_HIDDEN, IF_LOOK, IF_LOOKSPECIAL, IF_USE, IF_USESPECIAL, IF_UPDATE};
const unsigned long long build_marks[] = {MF_MOVEBLOCK, MF_SIGHTBLOCK, MF_INDOORS, MF_UWATER,    MF_NOMONST,
                                          MF_BANK,      MF_TAVERN,     MF_NOMAGIC, MF_DEATHTRAP, MF_ARENA,
                                          MF_NOEXPIRE,  MF_NOLAG,      MF_NOFIGHT};

} // namespace

TEST_CASE("characterize: what a client is shown")
{
    OpenWorld w;
    srandom(7);
    game().item_pool.init();
    ensure_see_map();

    const int litan = 1352, dorun = 1;
    std::vector<int> npcs = chars_where(is_npc, 400);
    REQUIRE(npcs.size() >= 40);
    std::vector<int> pool(npcs.begin() + 20, npcs.begin() + 36);
    pool.push_back(dorun);
    pool.push_back(litan);

    Listener ear_litan(MAXPLAYER - 1), ear_dorun(MAXPLAYER - 2);
    ear_litan.attach(litan);
    ear_dorun.attach(dorun);
    reset_view(ear_litan.c);
    reset_view(ear_dorun.c);

    int m0 = 0; /* a free tile well inside the map */
    for (int m = 200 * MAPX; m < (MAPY - 80) * MAPX && !m0; m++) {
        if (m % MAPX >= 200 && m % MAPX < MAPX - 80 && free_tile(m)) {
            m0 = m;
        }
    }
    REQUIRE(m0);
    stand(litan, m0 % MAPX, m0 / MAPX);
    stand(dorun, m0 % MAPX + 3, m0 / MAPX + 2);

    const int slot0 = STATS_ITEM1 + 400, nslots = 80;
    for (int k = 0; k < nslots; k++) {
        world.items[slot0 + k].used = USE_EMPTY;
    }

    auto put_item = [&](Rng &r, int m) {
        int in = slot0 + r.next(nslots);
        struct item &old = world.items[in];
        if (old.used != USE_EMPTY && !old.carried) {
            int om = old.x + old.y * MAPX;
            if (om >= 0 && om < MAPX * MAPY && world.map[om].it == (unsigned)in) {
                world.map[om].it = 0;
            }
        }
        unsigned long long f = 0;
        for (unsigned long long b : item_flags) {
            if (r.next(3) == 0) {
                f |= b;
            }
        }
        craft_item(in, r, r.range(1, 400), f);
        struct item &it = world.items[in];
        it.sprite[0] = r.range(1, 20000);
        it.sprite[1] = r.range(1, 20000);
        it.status[0] = r.range(0, 30);
        it.status[1] = r.range(0, 30);
        it.duration = r.next(4) ? r.range(1, 5000) : 0;
        it.placement = r.next(10);
        return in;
    };

    Rng r(2024);
    Digest d;
    static const unsigned long long checkpoints[] = {13100613515797283682ULL, 15897539535561377604ULL,
                                                     1053721679807450071ULL, 17852116044207677618ULL};
    const int rounds = 4000;

    for (int round = 0; round < rounds; round++) {
        bool first = r.next(2);
        int cn = first ? litan : dorun;
        Listener &ear = first ? ear_litan : ear_dorun;
        struct character &me = world.chars[cn];

        /* where the viewer is */
        switch (r.next(10)) {
        case 0: { /* a jump: inside, at an edge or corner, next to an NPC */
            lift(cn);
            switch (r.next(4)) {
            case 0:
                stand(cn, r.range(30, MAPX - 30), r.range(30, MAPY - 30));
                break;
            case 1:
                stand(cn, r.next(2) ? r.range(2, 12) : r.range(MAPX - 12, MAPX - 3),
                      r.next(2) ? r.range(2, 12) : r.range(MAPY - 12, MAPY - 3));
                break;
            case 2: {
                int co = npcs[r.next((int)npcs.size())];
                stand(cn, world.chars[co].x + r.range(-3, 3), world.chars[co].y + r.range(-3, 3));
                break;
            }
            default:
                stand(cn, m0 % MAPX + r.range(-6, 6), m0 / MAPX + r.range(-6, 6));
                break;
            }
            break;
        }
        case 1:
        case 2:
        case 3: { /* one step, any direction */
            int nx = me.x + r.range(-1, 1), ny = me.y + r.range(-1, 1);
            int nm = nx + ny * MAPX;
            if (nx > 1 && ny > 1 && nx < MAPX - 2 && ny < MAPY - 2 && !world.map[nm].ch) {
                lift(cn);
                me.x = me.tox = nx;
                me.y = me.toy = ny;
                world.map[nm].ch = cn;
            }
            break;
        }
        default:
            break;
        }

        /* tiles around him */
        int changes = r.next(4) == 0 ? 0 : r.range(1, 30);
        for (int k = 0; k < changes; k++) {
            int x = me.x + r.range(-17, 17), y = me.y + r.range(-17, 17);
            if (x < 1 || y < 1 || x >= MAPX - 1 || y >= MAPY - 1) {
                continue;
            }
            int m = x + y * MAPX;
            struct map &t = world.map[m];
            switch (r.next(10)) {
            case 0:
            case 1:
                t.light = r.next(5) == 0 ? 0 : r.range(0, 90);
                break;
            case 2:
                t.flags ^= 1ULL << r.range(32, 53);
                if (r.next(3) == 0) {
                    t.flags ^= MF_UWATER;
                }
                break;
            case 3:
                t.sprite = r.range(0, 20000);
                break;
            case 4:
                t.fsprite = r.next(2) ? r.range(1, 20000) : 0;
                break;
            case 5: {
                if (t.it) {
                    t.it = 0;
                    break;
                }
                int in = put_item(r, m);
                world.items[in].x = x;
                world.items[in].y = y;
                t.it = in;
                break;
            }
            case 6: { /* another character there */
                int co = pool[r.next((int)pool.size())];
                if (co == cn || t.ch) {
                    break;
                }
                lift(co);
                stand(co, x, y);
                struct character &o = world.chars[co];
                o.status = r.range(0, 255);
                o.status2 = r.range(0, 10);
                o.speed = r.range(0, 20);
                o.sprite_override = r.next(5) == 0 ? r.range(1, 20000) : 0;
                o.stunned = r.next(6) == 0;
                o.flags &= ~(CF_STONED | CF_INVISIBLE);
                if (r.next(6) == 0) {
                    o.flags |= CF_STONED;
                }
                if (r.next(8) == 0) {
                    o.flags |= CF_INVISIBLE;
                }
                o.hp[ST_TOTAL] = r.next(10) == 0 ? 0 : r.range(1, 300);
                o.a_hp = r.range(0, 300) * 1000;
                break;
            }
            case 7:
                if (t.ch && t.ch != (unsigned)cn) {
                    t.ch = 0;
                }
                break;
            case 8:
                t.flags ^= MF_INDOORS;
                break;
            default:
                t.dlight = r.range(0, 100);
                break;
            }
        }
        if (r.next(20) == 0) {
            world.globals->dlight = r.range(0, 255);
        }

        /* his own values */
        int vchanges = r.next(3) == 0 ? 0 : r.range(1, 6);
        for (int k = 0; k < vchanges; k++) {
            switch (r.next(16)) {
            case 0:
                me.flags ^= CF_INFRARED;
                break;
            case 1:
                if (r.next(3) == 0) {
                    me.flags ^= CF_BUILDMODE;
                    /* as god_build_start/leave_build_mode: the inventory goes to the holder and back,
                       in build mode it holds templates and markers */
                    memset(me.item, 0, sizeof(me.item));
                    me.citem = 0;
                }
                break;
            case 2:
                me.flags ^= CF_GOD;
                break;
            case 3:
                if (r.next(5) == 0) {
                    snprintf(me.name, sizeof(me.name), "%s%d", r.next(2) ? "Tomtane" : "Somebody with a long name ",
                             r.range(0, 99));
                }
                me.mode = r.range(0, 2);
                break;
            case 4:
                me.attrib[r.next(5)][r.next(STAT_PARTS)] = r.range(0, 120);
                break;
            case 5:
                me.hp[r.next(STAT_PARTS)] = r.range(0, 600);
                me.end[r.next(STAT_PARTS)] = r.range(0, 600);
                me.mana[r.next(STAT_PARTS)] = r.range(0, 600);
                break;
            case 6:
                me.skill[r.next(50)][r.next(STAT_PARTS)] = r.range(0, 120);
                break;
            case 7: { /* inventory: an item, nothing, or build-mode markers */
                int n = r.next(40);
                if (me.flags & CF_BUILDMODE && r.next(2)) {
                    for (int j = 0; j < 4; j++) {
                        n = r.next(40);
                        me.item[n] = 0x40000000 | (unsigned)build_marks[r.next((int)std::size(build_marks))];
                        switch (r.next(6)) {
                        case 0: /* a marker of no known flag */
                            me.item[n] = 0x40000000 | r.range(0, 30000);
                            break;
                        case 1: /* a sprite */
                            me.item[n] = 0x20000000 | r.range(1, 30000);
                            break;
                        case 2:
                        case 3: /* a template */
                            me.item[n] = r.range(1, MAXTITEM - 1);
                            break;
                        default:
                            break;
                        }
                    }
                } else if (me.flags & CF_BUILDMODE) { /* in build mode only templates: no items */
                    me.item[n] = r.next(3) ? r.range(1, MAXTITEM - 1) : 0;
                } else {
                    me.item[n] = r.next(3) ? put_item(r, 0) : 0;
                    if (me.item[n]) {
                        world.items[me.item[n]].carried = cn;
                    }
                }
                break;
            }
            case 8: {
                int n = r.next(20);
                me.worn[n] = r.next(3) ? put_item(r, 0) : 0;
                if (me.worn[n]) {
                    world.items[me.worn[n]].carried = cn;
                }
                break;
            }
            case 9: {
                int n = r.next(20);
                me.spell[n] = r.next(3) ? put_item(r, 0) : 0;
                if (me.spell[n]) {
                    world.items[me.spell[n]].carried = cn;
                    world.items[me.spell[n]].active = r.range(0, 5000);
                }
                break;
            }
            case 10: /* the held item: money of some size, an item, nothing */
                switch (r.next(3)) {
                case 0: {
                    static const int sizes[] = {5, 50, 500, 5000, 50000, 500000, 5000000};
                    me.citem = 0x80000000 | (unsigned)r.range(1, sizes[r.next(7)]);
                    break;
                }
                case 1:
                    me.citem = put_item(r, 0);
                    world.items[me.citem].carried = cn;
                    if (me.flags & CF_BUILDMODE && r.next(2)) {
                        me.citem = r.range(1, 30000);
                    }
                    break;
                default:
                    me.citem = 0;
                    break;
                }
                break;
            case 11:
                me.a_hp = r.range(0, 600000);
                me.a_end = r.range(0, 600000);
                me.a_mana = r.range(0, 600000);
                break;
            case 12:
                me.dir = r.range(0, 8);
                break;
            case 13:
                me.points = r.range(0, 100000);
                if (r.next(2)) {
                    me.points_tot = r.range(0, 1000000);
                }
                if (r.next(4) == 0) {
                    me.kindred ^= 1 << r.next(20);
                }
                break;
            case 14:
                me.gold = r.range(0, 1000000);
                if (r.next(2)) {
                    me.armor = r.range(0, 200);
                }
                if (r.next(2)) {
                    me.weapon = r.range(0, 200);
                }
                break;
            default: { /* an item he carries changed */
                int in = me.item[r.next(40)];
                if (in && !(me.flags & CF_BUILDMODE)) {
                    world.items[in].flags |= IF_UPDATE;
                    world.items[in].active = r.range(0, 5000);
                }
                break;
            }
            }
        }
        if (r.next(3) == 0) {
            me.flags |= CF_UPDATE;
        } else {
            me.flags &= ~CF_UPDATE;
        }
        world.globals->ticker += r.range(0, 40);
        world.globals->load = r.range(0, 100000);

        /* the speed-saving mode: load and the GF_SPEEDY switch (in and out at 8000 / 6500) */
        if (r.next(12) == 0) {
            world.globals->flags ^= GF_SPEEDY;
        }
        if (r.next(8) == 0) {
            static const int loads[] = {0, 6000, 6499, 6500, 7000, 8000, 8001, 9500};
            world.globals->load_avg = loads[r.next(8)];
        }

        game().view.update(ear.c);
        fold_bytes(d, ear.c.smap, sizeof(ear.c.smap));
        d.add(ear.c.vx);
        d.add(ear.c.vy);
        game().view.send_changes(ear.c);
        d.add(round);
        ear_litan.fold(d);
        ear_dorun.fold(d);
        fold_bytes(d, &ear.c.cpl, sizeof(ear.c.cpl));
        fold_bytes(d, ear.c.cmap, sizeof(ear.c.cmap));
        for (int k = 0; k < nslots; k++) {
            d.add((unsigned long long)world.items[slot0 + k].flags);
        }

        if ((round + 1) % (rounds / 4) == 0) {
            int at = (round + 1) / (rounds / 4) - 1;
            MESSAGE("view digest after ", round + 1, ": ", d.h);
            REQUIRE(d.h == checkpoints[at]); /* stop at the first difference (mutation checks) */
        }
    }

    /* leave the speed-saving mode, for whoever runs next */
    world.globals->load_avg = 0;
    game().view.update(ear_litan.c);
    ear_litan.fold(d);
    ear_dorun.fold(d);
    MESSAGE("view digest ", d.h);
    CHECK(d.h == 1612475117815193650ULL);
}

int ch_base_status(int n); /* tick.cpp */

TEST_CASE("characterize: what a client is shown: character animation groups")
{
    /* send_changes sends a character's status only when its group changes */
    Digest d;
    for (int n = -5; n < 300; n++) {
        d.add(n);
        d.add(ch_base_status(n));
    }
    MESSAGE("status groups digest ", d.h);
    CHECK(d.h == 3725815061886831077ULL);
}
