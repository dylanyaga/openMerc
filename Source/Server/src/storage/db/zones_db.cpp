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
 * The weather zones in world.db (zones_db.h). The snapshot writer gets them
 * as bytes (record_db.h's Change): every zone, encoded here, so write()
 * needs nothing from the game.
 */
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#include "storage/db/db.h"
#include "storage/db/zones_db.h"
#include "game/world/zones.h"
#include "app/game_log.h"

namespace {

void put_int(std::vector<unsigned char> &b, int64_t v)
{
    unsigned char x[8];

    memcpy(x, &v, sizeof(x));
    b.insert(b.end(), x, x + sizeof(x));
}

std::vector<unsigned char> encode(const Zones &zones)
{
    std::vector<unsigned char> b;

    put_int(b, (int64_t)zones.list.size());
    for (const Zone &z : zones.list) {
        put_int(b, z.id);
        put_int(b, (int64_t)z.name.size());
        b.insert(b.end(), z.name.begin(), z.name.end());
        put_int(b, (int64_t)z.effects.size());
        for (const ZoneEffect &e : z.effects) {
            put_int(b, e.kind);
            put_int(b, e.strength);
        }
    }
    return b;
}

bool write_zones(Db &db, const std::vector<unsigned char> &bytes)
{
    size_t p = 0;
    auto integer = [&]() {
        int64_t v;

        memcpy(&v, bytes.data() + p, sizeof(v));
        p += sizeof(v);
        return v;
    };

    if (!db.exec("DELETE FROM zone_effects; DELETE FROM zones")) {
        return false;
    }
    Stmt ins(db, "INSERT INTO zones (id, name) VALUES (?, ?)");
    Stmt eff(db, "INSERT INTO zone_effects (zone, kind, strength) VALUES (?, ?, ?)");

    for (int64_t n = integer(); n > 0; n--) {
        int64_t id = integer(), len = integer();
        std::string name((const char *)bytes.data() + p, (size_t)len);

        p += (size_t)len;
        ins.reset();
        ins.bind(1, id).bind(2, name);
        if (!ins.run()) {
            return false;
        }
        for (int64_t k = integer(); k > 0; k--) {
            int64_t kind = integer(), strength = integer();

            eff.reset();
            eff.bind(1, id).bind(2, std::string(zone_effect_name((int)kind))).bind(3, strength);
            if (!eff.run()) {
                return false;
            }
        }
    }
    return true;
}

} // namespace

ZonesTable::ZonesTable(Zones &zones) : zones_(zones), copy_(encode(zones))
{}

bool ZonesTable::save_all(Db &db)
{
    copy_ = encode(zones_);
    return write_zones(db, copy_);
}

int ZonesTable::load_all(Db &db, size_t *rows)
{
    Zones loaded;
    Stmt st(db, "SELECT id, name FROM zones ORDER BY id");

    while (st.step()) {
        Zone z;

        z.id = st.integer(0);
        z.name = st.text(1);
        loaded.list.push_back(std::move(z));
    }
    if (st.failed()) {
        return -1;
    }
    if (loaded.list.empty()) {
        return 0;
    }
    /* a zone's effects by kind number, so the list is in kind order */
    Stmt eff(db, "SELECT zone, kind, strength FROM zone_effects");

    while (eff.step()) {
        int kind = zone_effect_kind(eff.text(1));
        Zone *z = nullptr;

        for (Zone &c : loaded.list) {
            z = c.id == eff.integer(0) ? &c : z;
        }
        if (!z || !kind) {
            xlog("ERROR: database %s: zone_effects: zone %d, kind '%s' is not known", db.path().c_str(), eff.integer(0),
                 eff.text(1).c_str());
            return -1;
        }
        z->effects.push_back({kind, eff.integer(2)});
    }
    if (eff.failed()) {
        return -1;
    }
    for (Zone &z : loaded.list) {
        std::sort(z.effects.begin(), z.effects.end(),
                  [](const ZoneEffect &a, const ZoneEffect &b) { return a.kind < b.kind; });
    }
    zones_ = std::move(loaded);
    copy_ = encode(zones_);
    if (rows) {
        *rows = zones_.list.size();
    }
    return 1;
}

size_t ZonesTable::diff(std::vector<Change> &out)
{
    std::vector<unsigned char> now = encode(zones_);

    if (now == copy_) {
        return 0;
    }
    copy_ = now;
    out.push_back({this, 0, std::move(now)});
    return 1;
}

bool ZonesTable::write(Db &db, const Change *begin, const Change *end) const
{
    for (const Change *c = begin; c < end; c++) {
        if (!write_zones(db, c->bytes)) {
            return false;
        }
    }
    return true;
}
