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
 * The fog over the view: how thick it lies over each tile of the 34x34
 * window, 0..255 (game/fog.cpp). It comes from the tiles' weather zones
 * (the zone effects the server told, game/zone_weather.h) and is softened:
 * each tile's density is the average of the tiles around it (a tent
 * 5x5 tiles wide), so the fog thins out over two or three tiles where a
 * zone ends instead of stopping at a tile's edge. Tiles the player cannot
 * see are left out of the averages and have none themselves. Logic only: the
 * renderer reads `at()`, it is not called from here.
 */
#ifndef OPENMERC_CLIENT_FOG_H
#define OPENMERC_CLIENT_FOG_H

#include "core/common.h"
#include "game/client_map.h"
#include "game/zone_weather.h"

class WeatherLayer {
  public:
    /* the zone effect it spreads and how many tiles its tent reaches each way */
    explicit WeatherLayer(int kind = ZE_FOG, int radius = 2, bool rain_covers = false, bool daylight_only = false)
        : kind_(kind), radius_(radius), rain_covers_(rain_covers), daylight_only_(daylight_only)
    {}

    /* the density of every tile from the map's zones, once per server tick */
    void update(const ClientMap &map, const ZoneWeather &zones);

    /* the density of tile n (0..TILEX*TILEY-1) as 0..255 */
    unsigned char at(int n) const
    {
        return density_[n];
    }
    /* all densities, TILEX * TILEY of them, row after row (what the renderer takes) */
    const unsigned char *data() const
    {
        return density_;
    }
    /* every tile's light level 0..15 (0 for one not seen), the same way */
    const unsigned char *light_data() const
    {
        return light_;
    }
    /* 255 for every tile the fog must not touch (roofed, or out of the character's sight), 0 for the rest */
    const unsigned char *sheltered_data() const
    {
        return sheltered_;
    }
    /* whether any tile has fog (a frame without it needs no fog drawing) */
    bool any() const
    {
        return any_;
    }

  private:
    void shelter_behind_walls(const ClientMap &map);
    int cover(const ZoneWeather &zones, int zone) const;
    int kind_, radius_;
    bool rain_covers_;   /* rain over a zone also means heavy cloud cover over it */
    bool daylight_only_; /* the light level of every tile is the view's own daylight (cloud shadows), not what
                             lamps make of it: a lamp's pool of light is not darkened by a cloud */
    unsigned char density_[TILEX * TILEY] = {};
    unsigned char light_[TILEX * TILEY] = {};
    unsigned char sheltered_[TILEX * TILEY] = {};
    bool any_ = false;
};

#endif
