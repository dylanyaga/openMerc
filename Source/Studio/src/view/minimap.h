/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The minimap's picture maths, without a window: the whole map drawn `size` pixels wide (as the map is stored: "grid",
   or as the main view draws it: "iso", twice as wide as high), shown at a zoom of 1, 2, 4 or 8 around the camera. A
   point of the map has a "base" place on the unzoomed picture; the zoomed picture shows the part of the base that
   starts at `origin`. */
#ifndef STUDIO_MINIMAP_H
#define STUDIO_MINIMAP_H

#include <algorithm>
#include <cmath>
#include "view/projection.h"

struct MiniMap {
    bool iso = false;
    double size = 256; /* the width of the picture on screen; the height is size (grid) or size / 2 (iso) */
    int map_size = 1024;
    double zoom = 1;
    Vec origin; /* the base place at the picture's top-left corner */

    static constexpr double MAX_ZOOM = 8;

    double height() const
    {
        return iso ? size / 2 : size;
    }
    /* screen pixels per world pixel (iso) / per tile (grid), at zoom 1 */
    double scale() const
    {
        return iso ? size / (32.0 * (map_size - 1)) : size / map_size;
    }
    /* the unzoomed picture's place of a world point */
    Vec base(Vec w) const
    {
        if (iso) {
            const Vec left = tile_centre(0, 0);
            const double top = tile_centre(0, map_size - 1).y;

            return {(w.x - left.x) * scale(), (w.y - top) * scale()};
        }
        const Vec t = world_to_tile_f(w);

        return {(t.y + 0.5) * scale(), (t.x + 0.5) * scale()};
    }
    /* the world point at an unzoomed place */
    Vec world_at(Vec b) const
    {
        if (iso) {
            const Vec left = tile_centre(0, 0);
            const double top = tile_centre(0, map_size - 1).y;

            return {left.x + b.x / scale(), top + b.y / scale()};
        }
        return tile_centre(b.y / scale() - 0.5, b.x / scale() - 0.5);
    }
    /* the picture's size in base units that is shown */
    Vec shown() const
    {
        return {size / zoom, height() / zoom};
    }
    /* show the part around the world point `centre`, kept inside the picture */
    void centre_on(Vec centre)
    {
        const Vec b = base(centre), s = shown();

        origin.x = std::clamp(b.x - s.x / 2, 0.0, size - s.x);
        origin.y = std::clamp(b.y - s.y / 2, 0.0, height() - s.y);
    }
    /* where a world point is on the picture, in pixels from its top-left corner */
    Vec to_picture(Vec w) const
    {
        const Vec b = base(w);

        return {(b.x - origin.x) * zoom, (b.y - origin.y) * zoom};
    }
    /* the world point under a place on the picture */
    Vec from_picture(Vec p) const
    {
        return world_at({p.x / zoom + origin.x, p.y / zoom + origin.y});
    }
    /* the next zoom step up (+1) or down (-1) */
    static double step(double zoom, int direction)
    {
        return std::clamp(direction > 0 ? zoom * 2 : zoom / 2, 1.0, MAX_ZOOM);
    }
};

#endif
