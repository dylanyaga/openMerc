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
 * What each tile of the client's map shows: the sprite of its
 * item and its character from their state (status, speed, the tick), and the
 * offsets of the animation step. No drawing here: the draw list reads the
 * results (back, obj1, obj2, obj_xoff...) from the tiles.
 */
#include "core/compat.h"
#include "core/common.h"
#include "Common/char_motion.h"
#include "Common/item_motion.h"
#include "Common/speed_table.h"
#include "core/client.h"
#include "game/client_map.h"
#include "app/client_root.h"

static int speedo(const cmap &t)
{
    return speed_step(t.ch_speed, client().world.ctick);
}

/* how much of a tile's 32 pixels a motion that began at status d and takes s steps has covered: the ticks since it
   began (back through the speed table) against all it will take; a stunned character stays at his last step */
static int speedstep(const cmap &t, int d, int s, int update)
{
    int hard_step;
    int soft_step;
    int total_step;
    int speed;
    int dist;
    int z, m;

    speed = t.ch_speed;
    hard_step = t.ch_status - d;

    if (!update) {
        return 32 * hard_step / s;
    }

    z = client().world.ctick;
    soft_step = 0;
    m = hard_step;

    while (m) {
        z--;
        if (z < 0) {
            z = 19;
        }
        soft_step++;
        if (speed_step(speed, z)) {
            m--;
        }
    }
    while (1) {
        z--;
        if (z < 0) {
            z = 19;
        }
        if (speed_step(speed, z)) {
            break;
        }
        soft_step++;
    }

    z = client().world.ctick;
    total_step = soft_step;
    m = s - hard_step;

    while (1) {
        if (speed_step(speed, z)) {
            m--;
        }
        if (m < 1) {
            break;
        }
        z++;
        if (z > 19) {
            z = 0;
        }
        total_step++;
    }
    dist = 32 * (soft_step) / (total_step + 1);

    return dist;
}

/* the extra pictures of an action (ch_stat_off, 0..10): which group of 32 it uses */
static constexpr int action_group[] = {0, 1, 1, 6, 6, 2, 3, 4, 5, 7, 4};

/* the sprite with pictures for standing still (the others are drawn with the first one) */
static constexpr int IDLE_SPRITE = 22480;

/* how much of the way `whole` (in pixels, along one side of the screen) is behind him, `way` of 32 being all of it */
static int part_of(int whole, int way)
{
    return whole * way / 32;
}

int animate_char(cmap &t)
{
    const bool moves = !(t.flags & STUNNED), steps = moves && speedo(t);
    const CharMotion *m = char_motion(t.ch_status);

    if (!m) {
        xlog(0, "Unknown ch_status %d", t.ch_status);
        return t.ch_sprite;
    }
    const int at = t.ch_status - m->first;

    const int way = m->kind == CharMotion::Kind::Walk ? speedstep(t, m->first, m->frames, moves) : 0;

    /* a tile along the map's x is 16 pixels right and 8 down, one along its y 16 right and 8 up */
    t.obj_xoff = part_of(16 * (m->dx + m->dy), way);
    t.obj_yoff = part_of(8 * (m->dx - m->dy), way);
    if (m->kind == CharMotion::Kind::Stand) { /* standing: up goes on at every tick, stunned or not (as the original) */
        if (steps || t.ch_status == 0) {
            t.idle_ani = t.idle_ani >= 7 ? 0 : t.idle_ani + 1;
        }
        return t.ch_sprite + m->picture + (t.ch_sprite == IDLE_SPRITE ? t.idle_ani : 0);
    }
    if (steps) {
        t.ch_status = (unsigned char)(at + 1 < m->frames ? t.ch_status + 1 : m->first);
    }
    return t.ch_sprite + m->picture + at * m->pictures / m->frames +
           (m->kind == CharMotion::Kind::Act ? action_group[t.ch_stat_off] * ACT_PICTURES : 0);
}

int animate_item(cmap &t)
{
    const ItemMotion *m = item_motion(t.it_status);

    if (!m) {
        xlog(0, "Unknown it_status");
        return t.it_sprite;
    }
    if (m->by_clock()) {
        return t.it_sprite + client().world.ticker % m->pictures * m->apart;
    }
    const int at = t.it_status - m->first;

    if (m->pictures > 1 && speed_step(10, client().world.ctick)) {
        t.it_status = (unsigned char)(at + 1 < m->pictures ? t.it_status + 1 : m->first);
    }
    return t.it_sprite + at * m->apart;
}

void ClientMap::tick(void)
{
    int n, tmp;

    for (n = 0; n < TILEX * TILEY; n++) {
        tiles[n].back = 0;
        tiles[n].obj1 = 0;
        tiles[n].obj2 = 0;
        tiles[n].ovl_xoff = 0;
        tiles[n].ovl_yoff = 0;
    }

    for (n = 0; n < TILEX * TILEY; n++) {
        tiles[n].back = tiles[n].ba_sprite;

        // item
        if (tiles[n].it_sprite) {
            tmp = animate_item(tiles[n]);
            tiles[n].obj1 = tmp;
        }

        // character
        if (tiles[n].ch_sprite) {
            tmp = animate_char(tiles[n]);
            tiles[n].obj2 = tmp;
        }
    }
}
