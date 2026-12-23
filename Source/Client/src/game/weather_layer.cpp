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
 * One weather over the view (game/weather_layer.h).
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
    version_++;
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
    /* the average of the seen tiles round each one, those further off weighing less in both directions: first along
       the rows (what is there times its weight, and the weights), then those sums along the columns */
    int row_sum[TILEX * TILEY], row_weights[TILEX * TILEY];

    for (int n = 0; n < TILEX * TILEY; n++) {
        const int x = n % TILEX;

        row_sum[n] = row_weights[n] = 0;
        for (int d = max(-radius_, -x); d <= radius_ && x + d < TILEX; d++) {
            if (percent[n + d] >= 0) {
                const int w = radius_ + 1 - abs(d);

                row_sum[n] += percent[n + d] * w;
                row_weights[n] += w;
            }
        }
    }
    for (int n = 0; n < TILEX * TILEY; n++) {
        const int y = n / TILEX;
        int sum = 0, weights = 0;

        if (percent[n] < 0 || roofed[n]) { /* none out of sight or inside, however near it is */
            density_[n] = 0;
            continue;
        }
        for (int d = max(-radius_, -y); d <= radius_ && y + d < TILEY; d++) {
            const int w = radius_ + 1 - abs(d);

            sum += row_sum[n + d * TILEX] * w;
            weights += row_weights[n + d * TILEX] * w;
        }
        density_[n] = (unsigned char)((sum * 255 + weights * 50) / (weights * 100)); /* percent to 0..255, rounded */
        any_ = any_ || density_[n] > 0;
    }
}
