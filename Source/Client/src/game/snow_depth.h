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
 * How deep the snow lies on the things standing on each tile (the white caps
 * on trees, signs and the like). The zone's snow cover (game/weather_layer.h) is how
 * deep it lies on open ground; this is each tile's own depth, which follows
 * it up slowly and gives way at once when something warm stands there: it
 * melts away while a light burns, and when the light goes out the snow comes
 * back a little at a time, not at once. The depths are kept by the tile's place
 * in the world, so they stay as the player walks about; the first time a tile
 * is seen it has the depth of the zone. Not stored: a new session starts from
 * the zone's depth. Logic only: the draw list reads `at()`.
 */
#ifndef OPENMERC_CLIENT_SNOW_DEPTH_H
#define OPENMERC_CLIENT_SNOW_DEPTH_H

#include <cstdint>
#include <vector>

#include "core/common.h"
#include "game/client_map.h"
#include "game/weather_layer.h"

class SnowDepth {
  public:
    static constexpr int REFILL = 3; /* 1/256 steps of depth per tick: about 0.2 a second, full in ~20 minutes */
    static constexpr int MELT = 600; /* 1/256 steps per tick under a warm thing: gone in ~6 seconds */

    /* once per server tick, after the zone's snow cover has been updated */
    void update(const ClientMap &map, const WeatherLayer &cover)
    {
        if (!cover.any()) { /* no snow in view: what was remembered is stale */
            lasting_.clear();
            lasting_.shrink_to_fit();
            for (unsigned char &d : depth_) {
                d = 0;
            }
            return;
        }
        if (lasting_.empty()) {
            lasting_.assign(WORLD * WORLD, UNKNOWN);
        }
        for (int n = 0; n < TILEX * TILEY; n++) {
            const struct cmap &t = map[n];

            depth_[n] = 0;
            if (t.ba_sprite == SPR_EMPTY || t.x >= WORLD || t.y >= WORLD || (t.flags & ROOFED)) {
                continue;
            }
            uint16_t &s = lasting_[(size_t)t.y * WORLD + t.x];
            const int target = cover.at(n) * 256;

            if (t.flags & WARM) {
                s = (uint16_t)(s == UNKNOWN || s < MELT ? 0 : s - MELT);
            } else if (s == UNKNOWN || s > target) {
                s = (uint16_t)target; /* first seen, or the zone's snow has melted away: it follows down at once */
            } else {
                s = (uint16_t)(s + REFILL > target ? target : s + REFILL);
            }
            depth_[n] = (unsigned char)(s >> 8);
        }
    }
    /* the depth of the snow on what stands on view tile n, 0..255 */
    int at(int n) const
    {
        return depth_[n];
    }

  private:
    static constexpr int WORLD = 1024; /* the world's tiles each way */
    static constexpr uint16_t UNKNOWN = 0xFFFF;
    std::vector<uint16_t> lasting_; /* by world tile (y * WORLD + x): the depth in 1/256 steps, or UNKNOWN */
    unsigned char depth_[TILEX * TILEY] = {};
};

#endif
