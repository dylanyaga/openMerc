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
 * The map (MAPX x MAPY tiles of struct map) in world.db (schema
 * version 5): table map_chunks, one row per 32x32 chunk that isn't
 * all zeros, a BLOB column per field (the chunk's 1024 values, x first,
 * little-endian). A SlotTable (record_db.h): a change is one chunk, its
 * 1024 tiles in row order.
 */
#ifndef OPENMERC_MAP_DB_H
#define OPENMERC_MAP_DB_H

#include <cstddef>
#include <vector>

#include "storage/db/record_db.h"

#define MAP_CHUNK 32

struct map;

/* the tile's fields, in record order, appended to out (see stored_bytes) */
void map_stored_bytes(const struct map &m, std::string &out);

class MapTable : public SlotTable {
  public:
    MapTable();

    const char *name() const override
    {
        return "map_chunks";
    }
    bool save_all(Db &db) override;
    int load_all(Db &db, size_t *rows) override;
    size_t diff(std::vector<Change> &out) override;
    bool write(Db &db, const Change *begin, const Change *end) const override;

  private:
    std::vector<unsigned char> copy_;
};

#endif
