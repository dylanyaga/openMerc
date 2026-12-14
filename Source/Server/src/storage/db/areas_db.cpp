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
 * The map's named areas in world.db (areas_db.h): the snapshot writer gets them as bytes, every area encoded here.
 */
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#include "storage/db/areas_db.h"
#include "storage/db/db.h"
#include "game/world/area.h"

namespace {

void put_int(std::vector<unsigned char> &b, int64_t v)
{
    unsigned char x[8];

    memcpy(x, &v, sizeof(x));
    b.insert(b.end(), x, x + sizeof(x));
}

std::vector<unsigned char> encode(const Areas &areas)
{
    std::vector<unsigned char> b;

    put_int(b, (int64_t)areas.list.size());
    for (const Area &a : areas.list) {
        put_int(b, a.x1);
        put_int(b, a.y1);
        put_int(b, a.x2);
        put_int(b, a.y2);
        put_int(b, a.flag);
        put_int(b, (int64_t)a.name.size());
        b.insert(b.end(), a.name.begin(), a.name.end());
    }
    return b;
}

bool write_areas(Db &db, const std::vector<unsigned char> &bytes)
{
    size_t p = 0;
    auto integer = [&]() {
        int64_t v;

        memcpy(&v, bytes.data() + p, sizeof(v));
        p += sizeof(v);
        return v;
    };

    if (!db.exec("DELETE FROM areas")) {
        return false;
    }
    Stmt ins(db, "INSERT INTO areas (seq, x1, y1, x2, y2, name, how) VALUES (?, ?, ?, ?, ?, ?, ?)");
    int64_t seq = 0;

    for (int64_t n = integer(); n > 0; n--) {
        int64_t x1 = integer(), y1 = integer(), x2 = integer(), y2 = integer(), how = integer(), len = integer();
        std::string name((const char *)bytes.data() + p, (size_t)len);

        p += (size_t)len;
        ins.reset();
        ins.bind(1, seq++).bind(2, x1).bind(3, y1).bind(4, x2).bind(5, y2).bind(6, name).bind(7, how);
        if (!ins.run()) {
            return false;
        }
    }
    return true;
}

} // namespace

AreasTable::AreasTable(Areas &areas) : areas_(areas), copy_(encode(areas))
{}

bool AreasTable::save_all(Db &db)
{
    copy_ = encode(areas_);
    return write_areas(db, copy_);
}

int AreasTable::load_all(Db &db, size_t *rows)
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
    areas_ = std::move(loaded);
    copy_ = encode(areas_);
    if (rows) {
        *rows = areas_.list.size();
    }
    return 1;
}

size_t AreasTable::diff(std::vector<Change> &out)
{
    std::vector<unsigned char> now = encode(areas_);

    if (now == copy_) {
        return 0;
    }
    copy_ = now;
    out.push_back({this, 0, std::move(now)});
    return 1;
}

bool AreasTable::write(Db &db, const Change *begin, const Change *end) const
{
    for (const Change *c = begin; c < end; c++) {
        if (!write_areas(db, c->bytes)) {
            return false;
        }
    }
    return true;
}
