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
 * What falls or rises over the view (rain, snow, embers, crystals) is laid out
 * on the world in cells, one or none in each: falling.vert makes a small quad
 * for it. Here is which cells have to be asked, those whose drop can be seen.
 */
#ifndef OPENMERC_FALLING_H
#define OPENMERC_FALLING_H

#include <cmath>

#include "Common/sizes.h" /* TILEX, TILEY */
#include "gfx/fx_bits.h"
#include "gfx/render.h" /* WorldView */

/* the shader's uniform block Cells */
struct FallingCells {
    int first_x, first_y; /* the cells: from this one */
    int count_x, count_y; /* so many each way, and again for the next layer */
    unsigned int kind;    /* WEATHER_... */
    int layers;           /* (the shader finds out by the number of its vertex) */
    int unused[2];

    int vertices(void) const
    {
        return count_x * count_y * layers * 6;
    }
};

/* the ones for a canvas w x h; ground_x, ground_y: a canvas pixel (without the zoom) + these = the world's pixel */
inline FallingCells falling_cells(unsigned int kind, const WorldView &view, float ground_x, float ground_y, int w,
                                  int h)
{
    struct Layout {
        int w, h, reach, layers;
    };
    static constexpr Layout rain = {RAIN_CELL_W, RAIN_CELL_H, RAIN_REACH, RAIN_LAYERS},
                            snow = {SNOW_CELL_W, SNOW_CELL_H, SNOW_REACH, SNOW_LAYERS},
                            ember = {EMBER_CELL_W, EMBER_CELL_H, EMBER_REACH, EMBER_LAYERS},
                            glint = {GLINT_CELL_W, GLINT_CELL_H, GLINT_REACH, GLINT_LAYERS};
    static constexpr float ASIDE = 96.0f; /* the wind and their own ways carry them so far */
    static constexpr float BELOW = 10.0f; /* a ring, a crystal's arms */
    const Layout &cell = kind == WEATHER_RAIN || kind == WEATHER_RAIN_RINGS ? rain
                         : kind == WEATHER_SNOW                             ? snow
                         : kind == WEATHER_EMBERS                           ? ember
                                                                            : glint;
    /* the world's pixels the canvas shows, and those the window's tiles cover */
    const float cx = (float)view.zoom_x, cy = (float)view.zoom_y;
    const float left = cx - cx / view.zoom + ground_x, right = cx + ((float)w - cx) / view.zoom + ground_x;
    const float top = cy - cy / view.zoom + ground_y, bottom = cy + ((float)h - cy) / view.zoom + ground_y;
    const float grid_x = 16.0f * (float)(view.map_x + view.map_y), grid_y = 8.0f * (float)(view.map_x - view.map_y);
    /* the points on the ground they belong to */
    const float x0 = std::fmax(left - ASIDE, grid_x), x1 = std::fmin(right + ASIDE, grid_x + 16.0f * (TILEX + TILEY));
    const float y0 = std::fmax(top - BELOW, grid_y - 8.0f * TILEY),
                y1 = std::fmin(bottom + (float)cell.reach, grid_y + 8.0f * TILEX);
    FallingCells c = {};

    c.kind = kind;
    c.layers = cell.layers;
    if (x1 > x0 && y1 > y0) {
        c.first_x = (int)std::floor(x0 / (float)cell.w);
        c.first_y = (int)std::floor(y0 / (float)cell.h);
        c.count_x = (int)std::floor(x1 / (float)cell.w) - c.first_x + 1;
        c.count_y = (int)std::floor(y1 / (float)cell.h) - c.first_y + 1;
    }
    return c;
}

#endif
