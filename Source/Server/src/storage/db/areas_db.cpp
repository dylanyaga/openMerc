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
 * The map's named areas in world.db (areas_db.h).
 */
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#include "storage/db/areas_db.h"
#include "storage/db/db.h"
#include "game/world/area.h"

namespace {

void encode(const Areas &areas, ByteWriter &out)
{
    out.integer((int64_t)areas.list.size());
    for (const Area &a : areas.list) {
        out.integer(a.x1);
        out.integer(a.y1);
        out.integer(a.x2);
        out.integer(a.y2);
        out.integer(a.flag);
        out.text(a.name);
    }
}

bool write_areas(Db &db, ByteReader in)
{
    if (!db.exec("DELETE FROM areas")) {
        return false;
    }
    Stmt ins(db, "INSERT INTO areas (seq, x1, y1, x2, y2, name, how) VALUES (?, ?, ?, ?, ?, ?, ?)");
    int64_t seq = 0;

    for (int64_t n = in.integer(); n > 0; n--) {
        int64_t x1 = in.integer(), y1 = in.integer(), x2 = in.integer(), y2 = in.integer(), how = in.integer();
        std::string name = in.text();

        ins.reset();
        ins.bind(1, seq++).bind(2, x1).bind(3, y1).bind(4, x2).bind(5, y2).bind(6, name).bind(7, how);
        if (!ins.run()) {
            return false;
        }
    }
    return true;
}

int load(Areas &areas, Db &db, size_t &rows)
{
    Areas loaded;
    Stmt st(db, "SELECT x1, y1, x2, y2, name, how FROM areas ORDER BY seq");

    loaded.list.clear();
    while (st.step()) {
        Area a;

        a.x1 = (int)st.integer(0);
        a.y1 = (int)st.integer(1);
        a.x2 = (int)st.integer(2);
        a.y2 = (int)st.integer(3);
        a.name = st.text(4);
        a.flag = (int)st.integer(5);
        loaded.list.push_back(std::move(a));
    }
    if (st.failed()) {
        return -1;
    }
    if (loaded.list.empty()) {
        return 0;
    }
    areas = std::move(loaded);
    rows = areas.list.size();
    return 1;
}

} // namespace

EncodedTable areas_table(Areas &areas)
{
    return EncodedTable({.name = "areas",
                         .encode = [&areas](ByteWriter &out) { encode(areas, out); },
                         .write = write_areas,
                         .load = [&areas](Db &db, size_t &rows) { return load(areas, db, rows); }});
}
