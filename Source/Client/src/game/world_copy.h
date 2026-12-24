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
 * The client's copy of the world: what the server has told it, kept for
 * drawing and for the commands it sends. server_packets.cpp's
 * message handlers write it, tick() moves it on with each of the server's ticks.
 */
#ifndef OPENMERC_CLIENT_WORLD_COPY_H
#define OPENMERC_CLIENT_WORLD_COPY_H

#include "core/common.h"
#include "core/client.h"
#include "game/client_map.h"
#include "game/known_names.h"
#include "game/zone_weather.h"
#include "game/weather_layer.h"
#include "game/snow_depth.h"
#include "game/light_scene.h"
#include "game/spell_fx.h"
#include "gfx/render.h"

/* the minimap's marker for the player's own tile (white) */
inline constexpr color_t XMAP_PLAYER = 0xFFFFFF;

struct WorldCopy {
    ClientMap map;                   /* TILEX * TILEY tiles around the player (start()) */
    ZoneWeather zones;               /* the effects over each weather zone (ZoneWeather messages) */
    WeatherLayer puddles{ZE_WET, 2}; /* how wet the ground is over each tile (puddles) */
    struct Wind {
        int direction = 30; /* degrees, 0 = toward +x of the map; what the server last told (Wind message) */
        int strength = 40;  /* 0..100 */
    } wind;
    WeatherLayer ash{ZE_ASH, 3};             /* how thick the rising embers are over each tile */
    WeatherLayer dust{ZE_DUST, 3};           /* how thick the diamond dust glints over each tile */
    WeatherLayer snow{ZE_SNOW, 3};           /* how hard it snows over each tile */
    WeatherLayer snowcover{ZE_SNOWCOVER, 2}; /* how deep the snow lies over each tile */
    SnowDepth snow_depth;                    /* how deep the snow lies on what stands on each tile (caps on things) */
    WeatherLayer rain{ZE_RAIN, 3};           /* how hard it rains over each tile */
    WeatherLayer clouds{ZE_CLOUDS, 6, true,
                        true};   /* the cloud cover over each tile: a wide tent, clouds blend slowly; their
                                           shade follows the daylight, not a lamp's light */
    LightScene lights;           /* the sun, the lamps and what is in their way */
    SpellFx spell_fx;            /* the spell pictures running on characters (game/spell_fx.h) */
    WeatherLayer fog{ZE_FOG, 2}; /* the fog over each tile of the view, from the zones (tick()) */
    struct cplayer pl = {};      /* the player's character */
    struct look look = {};       /* the character or item looked at */
    struct look shop = {};       /* the shop, depot or corpse open */
    unsigned int show_look = 0, show_shop = 0;

    KnownNames names; /* the characters' names the server told */

    int ticker = 0; /* ticks applied (tick()): animations, the tick reply */
    int ctick = 0;  /* the server's tick within its second, 0..19 (the speed table's tick) */
    int load = 0;   /* the server's load in percent (the Status message) */

    /* the map seen so far, for the minimap */
    color_t xmap[1024 * 1024] = {}; /* the minimap: a colour per tile, 0 = unknown */
    unsigned int xmap_version = 1;  /* goes up when a colour of it changes */

    /* an empty map, before the first message */
    void start(void);
    /* one of the server's ticks has been applied: the animations and the weather go on by one */
    void tick(void);
};

#endif
