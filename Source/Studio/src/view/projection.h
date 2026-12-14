/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The game's isometric projection (Client draw_list.cpp / render.cpp copysprite), in "world pixels":
   a tile's sprite stands on its anchor, the bottom middle of the sprite's box. A floor sprite is 32 x 32
   with the tile's diamond (32 x 16) in its lower half. Moving one tile in x goes 16 right and 8 down,
   one in y 16 right and 8 up. */
#ifndef STUDIO_PROJECTION_H
#define STUDIO_PROJECTION_H

#include <cmath>

struct Vec {
    double x = 0, y = 0;
};

constexpr int DIAMOND_HALF_W = 16;
constexpr int DIAMOND_HALF_H = 8;

/* where the sprite of tile (x, y) stands (also fractional tiles) */
inline Vec tile_anchor(double x, double y)
{
    return {16 * (x + y) + 32, 8 * (x - y)};
}

/* the middle of the tile's diamond */
inline Vec tile_centre(double x, double y)
{
    Vec a = tile_anchor(x, y);

    return {a.x, a.y - DIAMOND_HALF_H};
}

/* the (fractional) tile under a world point; tile_centre of the result is the point */
inline Vec world_to_tile_f(Vec w)
{
    const double u = (w.x - 32) / 16, v = (w.y + DIAMOND_HALF_H) / 8;

    return {(u + v) / 2, (u - v) / 2};
}

/* the tile whose diamond holds the point */
inline void world_to_tile(Vec w, int &tx, int &ty)
{
    Vec t = world_to_tile_f(w);

    tx = (int)std::floor(t.x + 0.5);
    ty = (int)std::floor(t.y + 0.5);
}

/* the view: the world point at the middle of the area and the zoom (screen pixels per world pixel) */
struct Camera {
    Vec centre;
    double zoom = 1;

    Vec to_screen(Vec w, Vec area_middle) const
    {
        return {(w.x - centre.x) * zoom + area_middle.x, (w.y - centre.y) * zoom + area_middle.y};
    }
    Vec to_world(Vec s, Vec area_middle) const
    {
        return {(s.x - area_middle.x) / zoom + centre.x, (s.y - area_middle.y) / zoom + centre.y};
    }
};

/* keeps the camera's middle within the map (and a little beyond) given the map's side in tiles */
inline void clamp_camera(Camera &c, int map_size)
{
    const Vec left = tile_centre(0, 0), right = tile_centre(map_size - 1, map_size - 1);
    const Vec top = tile_centre(0, map_size - 1), bottom = tile_centre(map_size - 1, 0);

    c.centre.x = std::fmin(std::fmax(c.centre.x, left.x - 64), right.x + 64);
    c.centre.y = std::fmin(std::fmax(c.centre.y, top.y - 64), bottom.y + 64);
}

#endif
