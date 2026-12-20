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
 * The kinds of weather-zone effect: the numbers the protocol's ZoneEffect
 * carries and the server's zone table and the client's drawing both use.
 * A new kind is a number here, a name in the server's zone_effect_names
 * (game/world/zones.h) and its drawing in the client.
 */
#ifndef OPENMERC_COMMON_ZONE_EFFECTS_H
#define OPENMERC_COMMON_ZONE_EFFECTS_H

enum ZoneEffectKind {
    ZE_FOG = 1,
    ZE_CLOUDS = 2,    /* the shadows of drifting clouds on the ground */
    ZE_RAIN = 3,      /* rain falling, under heavier clouds */
    ZE_WET = 4,       /* how wet the ground is (puddles): a state the server works out, not content */
    ZE_SNOW = 5,      /* snow falling */
    ZE_SNOWCOVER = 6, /* how deep the snow lies (white ground, caps on things): a state, not content */
    ZE_ASH = 7,       /* burning ash rising: glowing embers that cool to grey as they climb */
    ZE_DUST = 8,      /* diamond dust: tiny ice crystals glinting in still air */
    ZE_KINDS          /* one past the last: the size of a table by kind */
};

#endif
