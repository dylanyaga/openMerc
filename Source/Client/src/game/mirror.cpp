/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The mirrors on the walls: see mirror.h. */
#include "core/compat.h"
#include <math.h>
#include "Common/char_motion.h"
#include "app/client_root.h"
#include "game/draw_list.h"
#include "game/mirror.h"

namespace {

/* a facing (DX_*) as a step on the map */
struct Step {
    int dir, x, y;
};
constexpr Step steps[] = {{DX_UP, 0, -1},      {DX_DOWN, 0, 1},      {DX_LEFT, -1, 0},    {DX_RIGHT, 1, 0},
                          {DX_LEFTUP, -1, -1}, {DX_LEFTDOWN, -1, 1}, {DX_RIGHTUP, 1, -1}, {DX_RIGHTDOWN, 1, 1}};

/* A mirror that faces -y turns (x, y) to (x, -y), one that faces +x to (-x, y); a picture with left and right exchanged
   is that of (-y, -x). So the picture to take is that of (y, -x) or of (-y, x). */
int seen_as(int dir, bool to_x)
{
    const int turn = to_x ? -1 : 1;

    for (const Step &s : steps) {
        if (s.dir == dir) {
            for (const Step &t : steps) {
                if (t.x == turn * s.y && t.y == -turn * s.x) {
                    return t.dir;
                }
            }
        }
    }
    return dir;
}

constexpr float REACH = 3; /* tiles from the wall */

} // namespace

int mirrored_picture(int status, int nr, bool to_x)
{
    const CharMotion *const is = char_motion(status);

    if (is) {
        const int from = seen_as(is->from, to_x), to = seen_as(is->to, to_x);

        for (const CharMotion &m : CHAR_MOTIONS) {
            if (m.kind == is->kind && m.from == from && m.to == to) {
                return nr + m.picture - is->picture;
            }
        }
    }
    return nr;
}

void look_into_mirrors(DrawList &list, int xoff, int yoff)
{
    const ClientMap &map = client().world.map;

    for (DrawItem &mirror : list.items) {
        if (mirror.kind != DrawItem::Mirror) {
            continue;
        }
        mirror.nr = 0;
        float nearest = 1e9f;

        const SpriteMirror &m = *mirror.mirror;
        const bool to_x = m.looks == SpriteMirror::South; /* else towards -y */

        for (const DrawItem &who : list.items) {
            if (who.kind != DrawItem::Sprite || !who.ch || abs(who.x - mirror.x) > 5 || abs(who.y - mirror.y) > 5) {
                continue;
            }
            const cmap &t = map[who.x + who.y * TILEX];
            /* from the middle of the mirror's tile, in tiles */
            const float across = (float)(who.xoff - xoff) / 32.0f, down = (float)(who.yoff - yoff) / 16.0f;
            const float x = (float)(who.x - mirror.x) + across + down, y = (float)(who.y - mirror.y) + across - down;
            const float before = (to_x ? x : -y) - 0.5f, beside = to_x ? y : x;

            if (who.nr != t.obj2 || before < 0.1f || before > REACH || fabsf(beside) > 0.95f ||
                hypotf(before, beside) >= nearest) {
                continue;
            }
            nearest = hypotf(before, beside);
            /* turned about the wall's front; but he goes back less than he should: seen from the side as here he would
               leave the glass with his second step away from it */
            const float behind = (before - 0.5f) * 0.1f;
            const float seen_x = to_x ? -behind : x, seen_y = to_x ? y : behind;

            mirror.nr = mirrored_picture(t.ch_status, who.nr, to_x);
            mirror.effect = who.effect;
            mirror.alpha = who.alpha;
            mirror.tint = who.tint;
            mirror.image_x = (int)lroundf(16 * (seen_x + seen_y)) + m.image_x;
            mirror.image_y = (int)lroundf(8 * (seen_x - seen_y)) + m.image_y;
            mirror.own_x = (int)lroundf(16 * (x + y));
            mirror.own_y = (int)lroundf(8 * (x - y));
        }
    }
}
