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
 * The fog over the view (game/fog.h).
 */
#include "core/compat.h"

#include <cstring>

#include "game/fog.h"

namespace {

const int RADIUS = 2; /* the tent reaches this many tiles each way */

} // namespace

void Fog::update(const ClientMap &map, const ZoneWeather &zones)
{
    int percent[TILEX * TILEY]; /* the zone's fog per seen tile, -1 for one not seen */
    bool fog = false;

    any_ = false;
    for (int n = 0; n < TILEX * TILEY; n++) {
        const struct cmap &t = map[n];

        /* a roofed tile, or one the character has no line of sight to, is sent but has no
           fog, and thins the fog of its neighbours */
        percent[n] = t.ba_sprite == SPR_EMPTY ? -1 : (t.flags & (ROOFED | INVIS)) ? 0 : zones.strength(t.zone, ZE_FOG);
        sheltered_[n] = (t.flags & (ROOFED | INVIS)) ? 255 : 0;
        light_[n] = percent[n] < 0 ? 0 : (unsigned char)(t.light & 15);
        fog = fog || percent[n] > 0;
    }
    if (!fog) { /* the usual case: nothing to average */
        memset(density_, 0, sizeof(density_));
        return;
    }
    for (int y = 0; y < TILEY; y++) {
        for (int x = 0; x < TILEX; x++) {
            int sum = 0, weights = 0;

            if (percent[x + y * TILEX] < 0) {
                density_[x + y * TILEX] = 0;
                continue;
            }
            for (int dy = -RADIUS; dy <= RADIUS; dy++) {
                for (int dx = -RADIUS; dx <= RADIUS; dx++) {
                    int xx = x + dx, yy = y + dy;

                    if (xx < 0 || xx >= TILEX || yy < 0 || yy >= TILEY || percent[xx + yy * TILEX] < 0) {
                        continue;
                    }
                    int w = (RADIUS + 1 - (dx < 0 ? -dx : dx)) * (RADIUS + 1 - (dy < 0 ? -dy : dy));

                    sum += percent[xx + yy * TILEX] * w;
                    weights += w;
                }
            }
            /* percent 0..100 to 0..255, rounded */
            int value = (sum * 255 + weights * 50) / (weights * 100);

            if (map[x + y * TILEX].flags & (ROOFED | INVIS)) {
                value = 0; /* none inside or out of sight, however near the fog */
            }

            density_[x + y * TILEX] = (unsigned char)value;
            any_ = any_ || value > 0;
        }
    }
}
