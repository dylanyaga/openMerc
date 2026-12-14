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
 * The map's named areas (game/world/area.h) in world.db (schema version 15): table areas, one row per area, as a
 * SlotTable (record_db.h).
 */
#ifndef OPENMERC_AREAS_DB_H
#define OPENMERC_AREAS_DB_H

#include <cstddef>
#include <vector>

#include "storage/db/record_db.h"

class Areas;

class AreasTable : public SlotTable {
  public:
    explicit AreasTable(Areas &areas);
    const char *name() const override
    {
        return "areas";
    }
    bool save_all(Db &db) override;
    /* a database without area rows loads as 0: the areas stay as they are */
    int load_all(Db &db, size_t *rows) override;
    size_t diff(std::vector<Change> &out) override;
    bool write(Db &db, const Change *begin, const Change *end) const override;

  private:
    Areas &areas_;
    std::vector<unsigned char> copy_;
};

#endif
