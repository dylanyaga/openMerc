/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "world/light.h"

#include <algorithm>
#include <cstdlib>

namespace {

/* the tile does not let sight through: the sight-block map flag, or an item that blocks sight lies on it */
bool blocks_sight(const MapData &map, int x, int y)
{
    if (x <= 0 || y <= 0 || x >= MAP_SIZE || y >= MAP_SIZE) {
        return true;
    }
    if (map.at(x, y).flags & 2) {
        return true;
    }
    const int i = map.item_at(x, y);

    return i >= 0 && (table_int(map.items[(size_t)i].table, "flags") & 2);
}

/* the sight of one light: the server's Visibility::Reach::fill and check_vis, on a small grid around the source */
struct Sight {
    static constexpr int R = LIGHT_DIST + 2, N = 2 * R + 1;
    int vis[N * N];
    int cx, cy;

    int &cell(int x, int y)
    {
        return vis[(x - cx + R) + (y - cy + R) * N];
    }
    bool reaches(const MapData &map, int x, int y, int ring)
    {
        if (blocks_sight(map, x, y)) {
            return false;
        }
        for (int dy = -1; dy <= 1; dy++) {
            for (int dx = -1; dx <= 1; dx++) {
                if ((dx || dy) && cell(x + dx, y + dy) == ring) {
                    return true;
                }
            }
        }
        return false;
    }
    void add(int x, int y, int v)
    {
        if (!cell(x, y)) {
            cell(x, y) = v;
        }
    }
    void fill(const MapData &map, int xc, int yc)
    {
        std::fill(vis, vis + N * N, 0);
        cx = xc;
        cy = yc;
        add(xc, yc, 1);
        for (int dist = 1; dist < LIGHT_DIST + 1; dist++) {
            for (int x = xc - dist; x <= xc + dist; x++) {
                if (reaches(map, x, yc - dist, dist)) {
                    add(x, yc - dist, dist + 1);
                }
                if (reaches(map, x, yc + dist, dist)) {
                    add(x, yc + dist, dist + 1);
                }
            }
            for (int y = yc - dist + 1; y <= yc + dist - 1; y++) {
                if (reaches(map, xc - dist, y, dist)) {
                    add(xc - dist, y, dist + 1);
                }
                if (reaches(map, xc + dist, y, dist)) {
                    add(xc + dist, y, dist + 1);
                }
            }
        }
    }
    /* the sight distance to a tile: the nearest reached tile among its neighbours, 0 = not seen */
    int see(int x, int y)
    {
        int best = 99;

        for (int dy = -1; dy <= 1; dy++) {
            for (int dx = -1; dx <= 1; dx++) {
                if (dx || dy) {
                    const int v = cell(x + dx, y + dy);

                    if (v && v < best) {
                        best = v;
                    }
                }
            }
        }
        return best == 99 ? 0 : best;
    }
};

} // namespace

int item_light(const PlacedItem &it)
{
    if (it.deleted) {
        return 0;
    }
    const TomlValue *l = table_find(it.table, "light");

    if (!l || l->type != TomlValue::Type::array || l->array.size() < 2) {
        return 0;
    }
    const bool active = table_int(it.table, "active") != 0;

    return (int)l->array[active ? 1 : 0].integer;
}

void LightMap::compute(const MapData &map, int fx0, int fy0, int fx1, int fy1)
{
    x0 = std::max(fx0, 0);
    y0 = std::max(fy0, 0);
    w = std::max(0, std::min(fx1, MAP_SIZE - 1) - x0 + 1);
    h = std::max(0, std::min(fy1, MAP_SIZE - 1) - y0 + 1);
    value.assign((size_t)w * h, 0);

    Sight sight;

    for (const PlacedItem &it : map.items) {
        const int stren = item_light(it);

        if (stren <= 0 || it.x < x0 - LIGHT_DIST || it.x > x0 + w + LIGHT_DIST || it.y < y0 - LIGHT_DIST ||
            it.y > y0 + h + LIGHT_DIST || it.x <= 0 || it.y <= 0 || it.x >= MAP_SIZE - 1 || it.y >= MAP_SIZE - 1) {
            continue;
        }
        auto add = [&](int x, int y, int v) {
            if (x >= x0 && y >= y0 && x < x0 + w && y < y0 + h) {
                value[(size_t)(x - x0) + (size_t)(y - y0) * w] += v;
            }
        };

        sight.fill(map, it.x, it.y);
        add(it.x, it.y, stren);
        /* the server's loop bounds: the square of LIGHTDIST round the source, the end excluded, inside the circle */
        const int xs = std::max(0, it.x - LIGHT_DIST), ys = std::max(0, it.y - LIGHT_DIST);
        const int xe = std::min(MAP_SIZE - 1, it.x + 1 + LIGHT_DIST),
                  ye = std::min(MAP_SIZE - 1, it.y + 1 + LIGHT_DIST);

        for (int y = ys; y < ye; y++) {
            for (int x = xs; x < xe; x++) {
                if ((x == it.x && y == it.y) ||
                    (it.x - x) * (it.x - x) + (it.y - y) * (it.y - y) > LIGHT_DIST * LIGHT_DIST + 1) {
                    continue;
                }
                const int v = sight.see(x, y);

                if (v) {
                    add(x, y, stren / (v * (std::abs(it.x - x) + std::abs(it.y - y))));
                }
            }
        }
    }
}
