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
 * One weather over the view: how much of it lies over each tile of the
 * window, 0..255. It comes from the tiles' weather zones
 * (the zone effects the server told, game/zone_weather.h) and is softened:
 * each tile's density is the average of the tiles around it (a tent a few
 * tiles wide), so a fog thins out over two or three tiles where its
 * zone ends instead of stopping at a tile's edge. Tiles the player cannot
 * see are left out of the averages and have none themselves. Logic only: the
 * renderer reads `at()`, it is not called from here.
 */
#ifndef OPENMERC_CLIENT_WEATHER_LAYER_H
#define OPENMERC_CLIENT_WEATHER_LAYER_H

#include "core/common.h"
#include "game/client_map.h"
#include "game/zone_weather.h"
#include "gfx/render.h" /* WeatherGrid */

class WeatherLayer {
  public:
    /* the zone effect it spreads and how many tiles its tent reaches each way */
    WeatherLayer(int kind, int radius, bool rain_covers = false, bool daylight_only = false)
        : kind_(kind), radius_(radius), rain_covers_(rain_covers), daylight_only_(daylight_only)
    {}

    /* the density of every tile from the map's zones, once per server tick */
    void update(const ClientMap &map, const ZoneWeather &zones);

    /* the density of tile n (0..TILEX*TILEY-1) as 0..255 */
    unsigned char at(int n) const
    {
        return density_[n];
    }
    /* what the renderer takes: the densities, every tile's light level (0 for one not seen) and which tiles it must not
       touch (roofed, or out of the character's sight) */
    WeatherGrid grid() const
    {
        return {density_, light_, sheltered_, version_};
    }
    /* whether any tile has fog (a frame without it needs no fog drawing) */
    bool any() const
    {
        return any_;
    }

  private:
    int cover(const ZoneWeather &zones, int zone) const;
    int kind_, radius_;
    bool rain_covers_;   /* rain over a zone also means heavy cloud cover over it */
    bool daylight_only_; /* the light level of every tile is the view's own daylight (cloud shadows), not what
                             lamps make of it: a lamp's pool of light is not darkened by a cloud */
    unsigned char density_[TILEX * TILEY] = {};
    unsigned char light_[TILEX * TILEY] = {};
    unsigned char sheltered_[TILEX * TILEY] = {};
    bool any_ = false;
    unsigned int version_ = 0; /* update()s so far */
};

#endif
