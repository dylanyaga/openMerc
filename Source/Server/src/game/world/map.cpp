/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The map: lights and characters stepping on and off tiles (map.h). */

#include <stdlib.h>

#include "core/server.h"
#include "core/entity.h"
#include "app/game.h"
#include "app/game_log.h"
#include "game/skills/skill_driver.h"

inline void Map::add_light_at(int x, int y, int v)
{
    Tile t = Tile::at(x, y);

    t->light += v;

    if (t->light < 0) {
        t->light = 0;
    }
}

void Map::add_light(int xc, int yc, int stren)
{
    int x, y, xs, ys, xe, ye, v, d, flag;
    unsigned long long prof;

    prof = game().profiler.start();

    add_light_at(xc, yc, stren);

    if (stren < 0) {
        flag = 1;
        stren = -stren;
    } else {
        flag = 0;
    }

    xs = max(0, xc - LIGHTDIST);
    ys = max(0, yc - LIGHTDIST);
    xe = min(MAPX - 1, xc + 1 + LIGHTDIST);
    ye = min(MAPY - 1, yc + 1 + LIGHTDIST);

    for (y = ys; y < ye; y++) {
        for (x = xs; x < xe; x++) {
            if (x == xc && y == yc) {
                continue;
            }
            if ((xc - x) * (xc - x) + (yc - y) * (yc - y) > (LIGHTDIST * LIGHTDIST + 1)) {
                continue;
            }
            if ((v = game().visibility.can_see_from(xc, yc, x, y, LIGHTDIST)) != 0) {
                d = stren / (v * (abs(xc - x) + abs(yc - y)));
                if (flag) {
                    add_light_at(x, y, -d);
                } else {
                    add_light_at(x, y, d);
                }
            }
        }
    }
    game().profiler.stop(9, prof);
}

void Map::change_light(int x, int y, int from, int to)
{
    if (from == to) {
        return;
    }
    if (from) {
        add_light(x, y, -from);
    }
    if (to) {
        add_light(x, y, to);
    }
}

void Map::compute_daylight(int xc, int yc)
{
    int xs, ys, xe, ye, x, y, v, d, best = 0;
    unsigned long long prof;

    prof = game().profiler.start();

    xs = max(0, xc - LIGHTDIST);
    ys = max(0, yc - LIGHTDIST);
    xe = min(MAPX - 1, xc + 1 + LIGHTDIST);
    ye = min(MAPY - 1, yc + 1 + LIGHTDIST);

    for (y = ys; y < ye; y++) {
        for (x = xs; x < xe; x++) {
            if ((xc - x) * (xc - x) + (yc - y) * (yc - y) > (LIGHTDIST * LIGHTDIST + 1)) {
                continue;
            }
            if (!Tile::at(x, y).has(MF_INDOORS)) {
                if ((v = game().visibility.can_see_from(xc, yc, x, y, LIGHTDIST)) == 0) {
                    continue;
                }
                d = 256 / (v * (abs(xc - x) + abs(yc - y)));
                if (d > best) {
                    best = d;
                }
            }
        }
    }
    if (best > 256) {
        best = 256;
    }
    Tile::at(xc, yc)->dlight = best;

    game().profiler.stop(18, prof);
}

namespace {

/* the tiles around x, y relit: every light source there (an item, lit or
   not, and a character's light) taken away or put back, and each tile's
   daylight share */
struct Relighting {
    /* -1: the sources' light is taken away, 1: it is put back */
    int sign;
    /* the tile's daylight share */
    void (*daylight)(Map &map, Tile t, int x, int y);
    /* the profiler's slot for it */
    int profile_slot;
    void run(Map &map, int x, int y) const;
};

void Relighting::run(Map &map, int x, int y) const
{
    int xs, ys, xe, ye, v, m;
    unsigned long long prof;

    prof = game().profiler.start();

    xs = max(1, x - LIGHTDIST);
    ys = max(1, y - LIGHTDIST);
    xe = min(MAPX - 2, x + 1 + LIGHTDIST);
    ye = min(MAPY - 2, y + 1 + LIGHTDIST);

    for (y = ys; y < ye; y++) {
        m = y * MAPX + xs;
        for (x = xs; x < xe; x++, m++) {
            Tile t(m);
            Item it = t.item();
            Character ch;

            if (it && (v = it.light_now()) != 0) {
                map.add_light(x, y, sign * v);
            }
            if ((ch = t.character())) {
                if ((v = ch->light) != 0) {
                    map.add_light(x, y, sign * v);
                }
            }
            daylight(map, t, x, y);
        }
    }

    game().profiler.stop(profile_slot, prof);
}

/* lights off: their light taken away, the daylight shares cleared */
const Relighting lights_off{.sign = -1, .daylight = [](Map &, Tile t, int, int) { t->dlight = 0; }, .profile_slot = 19};

/* lights on: their light put back, indoor tiles' daylight computed */
const Relighting lights_on{.sign = 1,
                           .daylight =
                                   [](Map &map, Tile t, int x, int y) {
                                       if (t.has(MF_INDOORS)) {
                                           map.compute_daylight(x, y);
                                       }
                                   },
                           .profile_slot = 20};

} // namespace

void Map::remove_lights(int x, int y)
{
    lights_off.run(*this, x, y);
}

void Map::add_lights(int x, int y)
{
    lights_on.run(*this, x, y);
}

void Map::reshape(int x, int y, const std::function<void()> &change)
{
    game().visibility.reset_go(x, y);
    remove_lights(x, y);
    change();
    game().visibility.reset_go(x, y);
    add_lights(x, y);
}

void Map::remove(Character c) // remove character from map
{
    Tile t = Tile(c.pos());
    Item it;

    t->ch = 0;
    if (const Tile next = Tile::at(c->tox, c->toy); next.to_character() == c) { /* not somebody else's: a body still
        says to be going where its player went */
        next->to_ch = 0;
    }

    if (c->light) {
        add_light(c->x, c->y, -c->light);
    }

    if (!c.is_body()) {
        if ((it = t.item()) && it.has(IF_STEPACTION)) {
            it.step_off(c);
        }
    }
}

namespace {

void stand_on(Character c, Tile t)
{
    t->ch = c.nr();
    if (c->light) { /* a body too: remove() takes it away again */
        game().map.add_light(t.x(), t.y(), c->light);
    }
}

/* What c stepped on acts. A gate lets it through to the tile behind (1) or turns it back (-1); a trap can kill it, or a
   god take it away from there, and a portal moves it (2). Returns whether that was the end of its step */
bool moved_by(Item it, Character c, Tile t)
{
    const int ret = it.step_on(c);

    if (Tile(c.pos()).nr() != t.nr()) {
        if (ret == 2) { /* CS, 991127: Support for step_teleport() */
            stand_on(c, Tile(c.pos()));
        }
        return true;
    }

    const int dx = c->x - c->frx, dy = c->y - c->fry;

    if ((ret != 1 && ret != -1) || abs(dx) > 1 || abs(dy) > 1) { /* (who did not walk there stays on the gate) */
        return false;
    }

    const auto is_free = [](Tile to) {
        return !to->ch && !to->to_ch;
    };
    const Tile behind = Tile::at(c->x + dx, c->y + dy), back = Tile::at(c->frx, c->fry);
    const Tile to = ret == 1 && is_free(behind) ? behind : back;

    if (!is_free(to)) {
        return false;
    }
    t->ch = 0;
    if (c->light) {
        game().map.add_light(c->x, c->y, -c->light);
    }
    c->x = to.x();
    c->y = to.y();
    stand_on(c, to);
    c.drop_orders();
    return true;
}

} // namespace

void Map::place(Character c) // set character to map and remove target character
{
    const Tile t(c.pos());

    /* it stands there before anything happens to it: what takes it away again finds it there, and its light */
    t->to_ch = 0;
    stand_on(c, t);

    if (!c.is_body()) {
        if (const Item it = t.item(); it && it.has(IF_STEPACTION) && moved_by(it, c, t)) {
            return;
        }

        if (t.has(MF_TAVERN) && c.is_player()) {
            c->tavern_x = c->x;
            c->tavern_y = c->y;
            chlog(c.nr(), "Entered tavern");
            game().login.log_out(c, c->connection, LO_TAVERN);
            return;
        }

        c.settle_magic();
    }

    if (!c.is_body() && t.has(MF_DEATHTRAP)) {
        c.log(0, "You entered a Deathtrap. You are dead!\n");
        chlog(c.nr(), "entered a Deathtrap");
        c.die(Character());
        return;
    }
    game().map.notice_see(c);
}
