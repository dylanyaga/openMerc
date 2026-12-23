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
 * The weather zones (game/world/zones.h) in world.db (schema version 14):
 * table zones (one row per zone), zone_effects (one row per effect of a
 * zone) and zone_climate with zone_climate_effects (the weather it may have
 * in each season), as one EncodedTable; and zone_ground (the state of the
 * puddles and the snow cover) and zone_weather (what the weather is doing
 * over each zone), as two more.
 */
#ifndef OPENMERC_ZONES_DB_H
#define OPENMERC_ZONES_DB_H

#include <vector>

#include "storage/db/encoded_table.h"

class Zones;
class ZoneGround;
class Weather;

/* a database without zone rows loads as 0: the zones stay as they are; the same for the other two */
EncodedTable zones_table(Zones &zones);

/* the wet and snowy ground of every zone (game().wetness, game().snow_cover), saved with the world so a restart does
   not start bare */
EncodedTable zone_ground_table(const std::vector<ZoneGround *> &grounds);

/* the weather over every zone (game().weather), so a restart goes on with the weather it had */
EncodedTable weather_table(Weather &weather);

#endif
