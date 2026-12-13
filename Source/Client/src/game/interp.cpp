/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* Smooth movement between ticks: see interp.h. */
#include "core/compat.h"
#include <math.h>
#include "core/common.h"
#include "core/client.h"
#include "game/client_map.h"
#include "game/draw_list.h"
#include "game/interp.h"

/* further than this (in pixels) in one tick is a jump (a teleport, a new area): no gliding */
static const int JUMP = 100;

/* the isometric position of a tile and its animation offset: tile x + 1 is 16 right and 8 down, tile y + 1 is
   16 right and 8 up (what copysprite does with xpos = x * 32, ypos = y * 32) */
static Interp::Pos position(const cmap &t)
{
    Interp::Pos p;

    p.x = 16 * (t.x + t.y) + t.obj_xoff;
    p.y = 8 * ((int)t.x - (int)t.y) + t.obj_yoff;
    return p;
}

void Interp::advance(const ClientMap &map)
{
    if (!map) {
        return;
    }
    prev.swap(cur);
    cur.clear();
    cam_prev = cam_cur;
    for (int n = 0; n < TILEX * TILEY; n++) {
        const cmap &t = map[n];

        if (t.ch_nr && t.ch_sprite) {
            cur[t.ch_nr] = position(t);
        }
    }
    cam_cur = position(map[(TILEX / 2) + (TILEY / 2) * MAPX]);
    ready = true;
}

void Interp::shift(int ch, float f, int *dx, int *dy) const
{
    const float rest = 1.0f - f;
    float sx = 0, sy = 0;
    const int cx = cam_cur.x - cam_prev.x, cy = cam_cur.y - cam_prev.y;

    *dx = *dy = 0;
    if (!ready || f >= 1.0f || abs(cx) > JUMP || abs(cy) > JUMP) {
        return;
    }
    sx = rest * (float)cx; /* the camera has not got there yet: the world is drawn further back */
    sy = rest * (float)cy;
    if (ch) {
        const auto a = prev.find(ch), b = cur.find(ch);

        if (a != prev.end() && b != cur.end() && abs(b->second.x - a->second.x) <= JUMP &&
            abs(b->second.y - a->second.y) <= JUMP) {
            sx -= rest * (float)(b->second.x - a->second.x); /* and the character not either */
            sy -= rest * (float)(b->second.y - a->second.y);
        }
    }
    *dx = (int)lroundf(sx);
    *dy = (int)lroundf(sy);
}

void Interp::apply(DrawList &list, float f) const
{
    if (!ready || f >= 1.0f) {
        return;
    }
    for (DrawItem &it : list.items) {
        int dx, dy;

        if (it.kind == DrawItem::Mask) { /* the window stays with the camera: the world moves under it */
            continue;
        }
        shift(it.ch, f, &dx, &dy);
        it.xoff += dx;
        it.yoff += dy;
    }
}
