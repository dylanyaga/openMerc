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
 * The fog over the view (game/weather_layer.h).
 */
#include "core/compat.h"

#include <cstring>

#include "game/weather_layer.h"

int WeatherLayer::cover(const ZoneWeather &zones, int zone) const
{
    int v = zones.strength(zone, kind_);
    const int falling = rain_covers_ ? zones.strength(zone, ZE_RAIN) : 0;
    const int snow = rain_covers_ ? zones.strength(zone, ZE_SNOW) : 0;
    const int rain = falling > snow ? falling : snow; /* rain or snow: heavy cloud cover over it */

    return rain > 0 && rain + 30 > v ? (rain + 30 > 100 ? 100 : rain + 30) : v;
}

void WeatherLayer::update(const ClientMap &map, const ZoneWeather &zones)
{
    int percent[TILEX * TILEY]; /* the zone's fog per seen tile, -1 for one not seen */
    bool fog = false;
    bool roofed[TILEX * TILEY]; /* the tile has a roof the weather does not reach */

    any_ = false;
    for (int n = 0; n < TILEX * TILEY; n++) {
        const struct cmap &t = map[n];

        /* roofed: indoors, unless the tile's zone lets its weather in */
        roofed[n] = (t.flags & ROOFED) && !zones.indoors(t.zone);

        /* a roofed tile is seen but has no fog, and thins the fog of its neighbours */
        percent[n] = t.ba_sprite == SPR_EMPTY ? -1 : roofed[n] ? 0 : cover(zones, t.zone);
        sheltered_[n] = roofed[n] ? 255 : 0;
        light_[n] = percent[n] < 0 ? 0 : (unsigned char)(t.light & 15);
        fog = fog || percent[n] > 0;
    }
    if (daylight_only_) {
        /* the light of the open ground that most of the view has: the 70th percentile of the seen, unroofed
           tiles' levels (a lamp lights a few tiles, the day or the night all of them) */
        int histogram[16] = {}, tiles = 0, ambient = 15;

        for (int n = 0; n < TILEX * TILEY; n++) {
            if (percent[n] >= 0 && !(map[n].flags & ROOFED)) {
                histogram[map[n].light & 15]++;
                tiles++;
            }
        }
        for (int level = 0, seen = 0; level < 16 && tiles > 0; level++) {
            seen += histogram[level];
            if (seen * 10 >= tiles * 7) {
                ambient = level;
                break;
            }
        }
        for (int n = 0; n < TILEX * TILEY; n++) {
            /* a tile with a light of its own (a lamp, a spell; map[n].lamp, 15 = none) is not shaded by a cloud
               as the open ground is: the brighter the light, the higher the level the shade is scaled by
               (darker, so less shadow) */
            int level = ambient + 15 - map[n].lamp;

            light_[n] = percent[n] < 0 ? 0 : (unsigned char)(level > 15 ? 15 : level);
        }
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
            for (int dy = -radius_; dy <= radius_; dy++) {
                for (int dx = -radius_; dx <= radius_; dx++) {
                    int xx = x + dx, yy = y + dy;

                    if (xx < 0 || xx >= TILEX || yy < 0 || yy >= TILEY || percent[xx + yy * TILEX] < 0) {
                        continue;
                    }
                    int w = (radius_ + 1 - (dx < 0 ? -dx : dx)) * (radius_ + 1 - (dy < 0 ? -dy : dy));

                    sum += percent[xx + yy * TILEX] * w;
                    weights += w;
                }
            }
            /* percent 0..100 to 0..255, rounded */
            int value = (sum * 255 + weights * 50) / (weights * 100);

            if (roofed[x + y * TILEX]) {
                value = 0; /* none inside or out of sight, however near the fog */
            }

            density_[x + y * TILEX] = (unsigned char)value;
            any_ = any_ || value > 0;
        }
    }
}
