/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "core/compat.h"

#include <cmath>
#include "platform/platform.h"
#include "platform/keys.h"
#include "core/common.h"
#include "Common/packet.h"
#include "core/client.h"
#include "game/iso.h"
#include "game/layout.h"
#include "game/mouse.h"
#include "app/client_root.h"
#include "app/app.h"
#include "platform/sound.h"

/* the canvas point as it was before the world was drawn zoomed */
static ui_point unzoomed(int x, int y)
{
    const float zoom = client().layout.world_zoom;
    int cx, cy;

    if (zoom == 1.0f) {
        return {x, y};
    }
    ui_zoom_centre(&cx, &cy);
    return {cx + (int)std::lround((float)(x - cx) / zoom), cy + (int)std::lround((float)(y - cy) / zoom)};
}

/* the tile (tx, ty of the TILEX x TILEY grid) under the canvas point x, y; false outside the world's box. For what is
   drawn right and down pixels from its tile's place: the tile it would stand on if the point were on it */
static bool tile_under(int x, int y, int *tile_x, int *tile_y, int right = 0, int down = 0)
{
    int tx, ty;

    const ui_point point = unzoomed(x, y), at = iso_tile32(client().layout, point.x - right, point.y - down);

    tx = at.x;
    ty = at.y;
    if (tx < client().layout.map_x0 * 32 || tx >= (client().layout.map_x1 + 1) * 32 ||
        ty < client().layout.map_y0 * 32 || ty >= (client().layout.map_y1 + 1) * 32) {
        return false;
    }

    *tile_x = tx / 32;
    *tile_y = ty / 32;
    return true;
}

/* the tiles round one in the order a click tries them: what stands on a tile is drawn above it, so the tiles in front
   of the point come first */
static constexpr int near_tiles[][2] = {{0, 0},   {1, -1}, {2, -2}, {1, 0},  {0, 1},   {-1, 0}, {0, -1},
                                        {1, -2},  {2, -1}, {1, 1},  {-1, 1}, {-1, -1}, {2, 0},  {0, 2},
                                        {-2, 0},  {0, -2}, {1, 2},  {-1, 2}, {-1, -2}, {2, 1},  {-2, 1},
                                        {-2, -1}, {2, 2},  {-2, 2}, {-2, -2}};
static constexpr int NEAR_ALL = sizeof(near_tiles) / sizeof(near_tiles[0]);

/* the nearest of the first `count` tiles round tx, ty that has the flag: its place in the map, -1 for none */
static int nearest_with(unsigned flag, int tx, int ty, int count)
{
    for (int n = 0; n < count; n++) {
        const int x = tx + near_tiles[n][0], y = ty + near_tiles[n][1];

        if (x >= 0 && x < TILEX && y >= 0 && y < TILEY && (client().world.map[x + y * TILEX].flags & flag)) {
            return x + y * TILEX;
        }
    }
    return -1;
}

/* the same for the items about the canvas point, each where it is drawn: one on a table is above its tile */
static int nearest_item(int x, int y)
{
    int best = -1, tx, ty, count = NEAR_ALL;

    for (int m = 0; m < TILEX * TILEY; m++) {
        const cmap &t = client().world.map[m];

        if (!(t.flags & ISITEM) || !tile_under(x, y, &tx, &ty, t.it_x, t.it_y)) {
            continue;
        }
        for (int n = 0; n < count; n++) {
            if (m % TILEX == tx + near_tiles[n][0] && m / TILEX == ty + near_tiles[n][1]) {
                best = m;
                count = n; /* only a nearer one is better */
            }
        }
    }
    return best;
}

/* the table whose top is under the canvas point, -1 for none */
static int table_under(int x, int y)
{
    int tx, ty;

    for (int m = 0; m < TILEX * TILEY; m++) {
        const cmap &t = client().world.map[m];

        if ((t.flags & ISSURFACE) && tile_under(x, y, &tx, &ty, t.it_x, t.it_y) && m == tx + ty * TILEX) {
            return m;
        }
    }
    return -1;
}

/* the tile under the point that takes clicks, false for none */
static bool clicked_tile(int x, int y, int *tx, int *ty)
{
    const Layout &l = client().layout;

    return tile_under(x, y, tx, ty) && *tx >= l.map_x0 && *tx <= l.map_x1 && *ty >= l.map_y0 && *ty <= l.map_y1;
}

/* the item that was there in the last frame: a tick may have come since, the player gone on or the item been taken */
static int item_now_at(int map_x, int map_y)
{
    const ClientMap &map = client().world.map;
    const int x = map_x - map[0].x, y = map_y - map[0].y;

    return x >= 0 && x < TILEX && y >= 0 && y < TILEY && (map[x + y * TILEX].flags & ISITEM) ? x + y * TILEX : -1;
}

/* the item whose picture is under the point in the last frame; a wall, a tree or a table hides what is behind it, people
   do not */
int world_item_under(int x, int y)
{
    const ui_point point = unzoomed(x, y);
    int tx, ty;

    if (!clicked_tile(x, y, &tx, &ty)) {
        return -1;
    }
    const DrawItem *thing = thing_drawn_at(client().screen.draw_list, *app().renderer, point.x, point.y);

    return thing && thing->item ? item_now_at(thing->map_x, thing->map_y) : -1;
}

/* what the tile marked under the mouse is there for (screen.tile_type) */
enum TileType {
    TILE_NONE = -1,
    TILE_FLOOR = 0,
    TILE_ITEM = 1,
    TILE_CHARACTER = 2,
    TILE_TABLE = 3 /* where the held thing goes */
};

static void mark_tile(int m, TileType type)
{
    client().screen.tile_x = m % TILEX;
    client().screen.tile_y = m / TILEX;
    client().screen.tile_type = type;
}

/* whether the mouse button has come up; what the player then does ends the autowalk */
static bool released(int state, int button)
{
    if (state != button) {
        return false;
    }
    client().input.xmove = 0;
    return true;
}

/* no key: walk there, or turn that way */
static void walk_to(int m, int state)
{
    const cmap &t = client().world.map[m];

    mark_tile(m, TILE_FLOOR);
    client().input.hightlight = HL_MAP;
    client().input.cursor_type = CT_WALK;
    if (released(state, MS_RB_UP)) {
        client().commands.turn(t.x, t.y);
    } else if (released(state, MS_LB_UP)) {
        client().commands.move(t.x, t.y);
    }
}

/* Shift: use or take the item there or near it, or put down what the player holds */
static void item_at(int x, int y, int m, int state)
{
    const bool holding = client().world.pl.citem != 0;
    const int pointed = holding ? table_under(x, y) : world_item_under(x, y);
    const int near = holding || pointed >= 0 ? pointed : nearest_item(x, y);

    if (near >= 0) {
        m = near;
    }
    const cmap &t = client().world.map[m];

    if (holding && (t.flags & ISNOREACH) && !(t.flags & ISITEM)) { /* nothing is offered: he could not get there */
        return;
    }
    if (holding) {
        client().input.hightlight = HL_MAP;
        client().input.cursor_type = CT_DROP;
    }
    if (!(t.flags & ISITEM)) {
        mark_tile(m, !holding ? TILE_NONE : t.flags & ISSURFACE ? TILE_TABLE : TILE_FLOOR);
        if (holding && released(state, MS_LB_UP)) {
            client().commands.drop(t.x, t.y);
        }
        return;
    }
    mark_tile(m, TILE_ITEM);
    client().input.hightlight = HL_MAP;
    client().input.cursor_type = t.flags & ISUSABLE ? CT_USE : holding ? CT_NONE : CT_TAKE;
    if (released(state, MS_LB_UP)) {
        if (t.flags & ISUSABLE) {
            client().commands.use(t.x, t.y);
            client().screen.noshop = 0;
        } else {
            client().commands.pickup(t.x, t.y);
        }
    } else if (released(state, MS_RB_UP)) {
        client().commands.look_item(t.x, t.y);
    }
}

/* the character at the tile or near it is marked; its place in the map, -1 for none */
static int character_near(int m)
{
    const int near = nearest_with(ISCHAR, m % TILEX, m / TILEX, NEAR_ALL);

    mark_tile(near >= 0 ? near : m, near >= 0 ? TILE_CHARACTER : TILE_NONE);
    if (near >= 0) {
        client().input.hightlight = HL_MAP;
    }
    return near;
}

static void look_at_character(int cn)
{
    client().commands.look(cn);
    client().screen.noshop = 0;
}

/* Ctrl: attack a character, or give him what the player holds */
static void attack_at(int m, int state)
{
    const int near = character_near(m);

    if (near < 0) {
        return;
    }
    const int cn = client().world.map[near].ch_nr;
    const bool holding = client().world.pl.citem != 0;

    client().input.cursor_type = holding ? CT_GIVE : CT_HIT;
    if (released(state, MS_LB_UP)) {
        if (holding) {
            client().commands.give(cn);
        } else {
            client().commands.attack(cn);
        }
    } else if (released(state, MS_RB_UP)) {
        look_at_character(cn);
    }
}

/* Alt: select a character, or nobody any more */
static void select_at(int m, int state)
{
    const int near = character_near(m);
    int &selected = client().input.selected_char;

    if (near < 0) {
        if (state == MS_LB_UP) {
            selected = 0;
        }
        return;
    }
    const int cn = client().world.map[near].ch_nr;

    client().input.cursor_type = CT_SEL;
    if (released(state, MS_LB_UP)) {
        selected = selected == cn ? 0 : cn;
    } else if (released(state, MS_RB_UP)) {
        look_at_character(cn);
    }
}

void mouse_mapbox(int x, int y, int state)
{
    int tx, ty;

    if (!tile_under(x, y, &tx, &ty)) {
        return;
    }
    client().screen.tile_x = client().screen.tile_y = -1;
    client().screen.tile_type = TILE_NONE;
    if (!clicked_tile(x, y, &tx, &ty)) {
        return;
    }
    const int m = tx + ty * TILEX;

    switch (held_keys()) {
    case 0:
        walk_to(m, state);
        break;
    case HELD_SHIFT:
        item_at(x, y, m, state);
        break;
    case HELD_CTRL:
        attack_at(m, state);
        break;
    case HELD_ALT:
        select_at(m, state);
        break;
    }
}
