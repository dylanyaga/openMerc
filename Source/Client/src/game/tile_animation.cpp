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
 * What each tile of the client's map shows (was engine.cpp): the sprite of its
 * item and its character from their state (status, speed, the tick), and the
 * offsets of the animation step. No drawing here: eng_display reads the
 * results (back, obj1, obj2, obj_xoff...) from the tiles.
 */
#include "core/compat.h"
#include "core/common.h"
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

/*
 * What a character does, by its status: a motion runs through `ticks` statuses from `first` on and starts over; the
 * server ends it by sending another status. Its pictures begin at `picture` in the character's set (Turn and Act: as
 * many as ticks). While it runs the character moves from the tile it left to the one it goes to: by the step's
 * share of 32 divided by across and down (0 = not that way).
 */
struct Motion {
    int first, ticks, pictures, picture;
    int across, down;
    bool act; /* the pictures depend on the action too (action_group) */
};

static constexpr Motion stand(int dir) /* 0..7: up, down, left, right, left-up, left-down, right-up, right-down */
{
    return {dir, 1, 1, 8 * dir, 0, 0, false};
}
static constexpr Motion turn(int n) /* sixteen quarter turns of four ticks */
{
    return {96 + 4 * n, 4, 4, 128 + 4 * n, 0, 0, false};
}
static constexpr Motion act(int dir) /* 0..3: up, down, left, right */
{
    return {160 + 8 * dir, 8, 8, 192 + 8 * dir, 0, 0, true};
}

static constexpr Motion motions[] = {
        stand(0),
        stand(1),
        stand(2),
        stand(3),
        stand(4),
        stand(5),
        stand(6),
        stand(7),
        {16, 8, 8, 64, -2, 4, false},   /* walk up */
        {24, 8, 8, 72, 2, -4, false},   /* walk down */
        {32, 8, 8, 80, -2, -4, false},  /* walk left */
        {40, 8, 8, 88, 2, 4, false},    /* walk right */
        {48, 12, 8, 96, -1, 0, false},  /* walk left and up: a longer way, the same eight pictures */
        {60, 12, 8, 104, 0, -2, false}, /* walk left and down */
        {72, 12, 8, 112, 0, 2, false},  /* walk right and up */
        {84, 12, 8, 120, 1, 0, false},  /* walk right and down */
        turn(0),
        turn(1),
        turn(2),
        turn(3),
        turn(4),
        turn(5),
        turn(6),
        turn(7),
        turn(8),
        turn(9),
        turn(10),
        turn(11),
        turn(12),
        turn(13),
        turn(14),
        turn(15),
        act(0),
        act(1),
        act(2),
        act(3),
};

static const Motion *motion_of(int status)
{
    for (const Motion &m : motions) {
        if (status >= m.first && status < m.first + m.ticks) {
            return &m;
        }
    }
    return nullptr;
}

int animate_char(cmap &t)
{
    const bool moves = !(t.flags & STUNNED), steps = moves && speedo(t);
    const Motion *m = motion_of(t.ch_status);

    if (!m) {
        xlog(0, "Unknown ch_status %d", t.ch_status);
        return t.ch_sprite;
    }
    const int at = t.ch_status - m->first;

    const int way = m->across || m->down ? speedstep(t, m->first, m->ticks, moves) : 0;

    t.obj_xoff = m->across ? way / m->across : 0;
    t.obj_yoff = m->down ? way / m->down : 0;
    if (m->ticks == 1) { /* standing: up goes on at every tick, stunned or not (as the original) */
        if (steps || t.ch_status == 0) {
            t.idle_ani = t.idle_ani >= 7 ? 0 : t.idle_ani + 1;
        }
        return t.ch_sprite + m->picture + (t.ch_sprite == IDLE_SPRITE ? t.idle_ani : 0);
    }
    if (steps) {
        t.ch_status = (unsigned char)(at + 1 < m->ticks ? t.ch_status + 1 : m->first);
    }
    return t.ch_sprite + m->picture + at * m->pictures / m->ticks + (m->act ? action_group[t.ch_stat_off] * 32 : 0);
}

/* an item's animation, by its status in the same way: so many pictures, each `apart` from the one before */
struct ItemMotion {
    int first, ticks, apart;
};

static constexpr ItemMotion item_motions[] = {
        {0, 1, 0}, /* still */
        {1, 1, 0}, /* still */
        {2, 4, 2}, {6, 2, 1}, {8, 8, 1}, {16, 5, 1},
};
static constexpr int ITEM_LONG = 21; /* 64 pictures, one a tick */

int animate_item(cmap &t)
{
    if (t.it_status == ITEM_LONG) {
        return t.it_sprite + (client().world.ticker & 63);
    }
    for (const ItemMotion &m : item_motions) {
        const int at = t.it_status - m.first;

        if (at < 0 || at >= m.ticks) {
            continue;
        }
        if (m.ticks > 1 && speed_step(10, client().world.ctick)) {
            t.it_status = (unsigned char)(at + 1 < m.ticks ? t.it_status + 1 : m.first);
        }
        return t.it_sprite + at * m.apart;
    }
    xlog(0, "Unknown it_status");
    return t.it_sprite;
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
