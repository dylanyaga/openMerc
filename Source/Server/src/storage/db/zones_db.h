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
 * in each season), as one SlotTable (record_db.h); and zone_ground (the state of the
 * puddles and the snow cover) and zone_weather (what the weather is doing
 * over each zone), as two more.
 */
#ifndef OPENMERC_ZONES_DB_H
#define OPENMERC_ZONES_DB_H

#include <cstddef>
#include <vector>

#include "storage/db/record_db.h"

class Zones;
class ZoneGround;
class Weather;

class ZonesTable : public SlotTable {
  public:
    explicit ZonesTable(Zones &zones);
    const char *name() const override
    {
        return "zones";
    }
    bool save_all(Db &db) override;
    /* a database without zone rows loads as 0: the zones stay as they are */
    int load_all(Db &db, size_t *rows) override;
    size_t diff(std::vector<Change> &out) override;
    bool write(Db &db, const Change *begin, const Change *end) const override;

  private:
    Zones &zones_;
    std::vector<unsigned char> copy_;
};

/* The wet and snowy ground of every zone (game().wetness, game().snow_cover),
   saved with the world so a restart does not start bare. */
class ZoneGroundTable : public SlotTable {
  public:
    explicit ZoneGroundTable(std::vector<ZoneGround *> grounds);
    const char *name() const override
    {
        return "zone_ground";
    }
    bool save_all(Db &db) override;
    /* a database without rows loads as 0: the ground stays as it is */
    int load_all(Db &db, size_t *rows) override;
    size_t diff(std::vector<Change> &out) override;
    bool write(Db &db, const Change *begin, const Change *end) const override;

  private:
    std::vector<ZoneGround *> grounds_;
    std::vector<unsigned char> copy_;
};

/* The weather over every zone (game().weather), so a restart goes on with the weather it had. */
class WeatherTable : public SlotTable {
  public:
    explicit WeatherTable(Weather &weather);
    const char *name() const override
    {
        return "zone_weather";
    }
    bool save_all(Db &db) override;
    /* a database without rows loads as 0: the weather stays as it is */
    int load_all(Db &db, size_t *rows) override;
    size_t diff(std::vector<Change> &out) override;
    bool write(Db &db, const Change *begin, const Change *end) const override;

  private:
    Weather &weather_;
    std::vector<unsigned char> copy_;
};

#endif
