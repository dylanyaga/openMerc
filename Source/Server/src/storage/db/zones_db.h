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
 * The weather zones (game/world/zones.h) in world.db (schema version 11):
 * table zones (one row per zone) and zone_effects (one row per effect of a
 * zone), as one SlotTable (record_db.h).
 */
#ifndef OPENMERC_ZONES_DB_H
#define OPENMERC_ZONES_DB_H

#include <cstddef>
#include <vector>

#include "storage/db/record_db.h"

class Zones;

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

#endif
