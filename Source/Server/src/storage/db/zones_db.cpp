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
#include "game/world/weather.h"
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
        put_int(b, z.indoors ? 1 : 0);
        put_int(b, (int64_t)z.effects.size());
        for (const ZoneEffect &e : z.effects) {
            put_int(b, e.kind);
            put_int(b, e.strength);
        }
        for (const std::vector<WeatherSpell> &list : z.climate) {
            put_int(b, (int64_t)list.size());
            for (const WeatherSpell &w : list) {
                put_int(b, w.weight);
                put_int(b, w.hours_lo);
                put_int(b, w.hours_hi);
                put_int(b, (int64_t)w.effects.size());
                for (const SpellEffect &e : w.effects) {
                    put_int(b, e.kind);
                    put_int(b, e.lo);
                    put_int(b, e.hi);
                }
            }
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

    if (!db.exec("DELETE FROM zone_climate_effects; DELETE FROM zone_climate; DELETE FROM zone_effects; DELETE FROM "
                 "zones")) {
        return false;
    }
    Stmt ins(db, "INSERT INTO zones (id, name, indoors) VALUES (?, ?, ?)");
    Stmt eff(db, "INSERT INTO zone_effects (zone, kind, strength) VALUES (?, ?, ?)");
    Stmt clim(db,
              "INSERT INTO zone_climate (zone, season, entry, weight, hours_lo, hours_hi) VALUES (?, ?, ?, ?, ?, ?)");
    Stmt climfx(db, "INSERT INTO zone_climate_effects (zone, season, entry, kind, lo, hi) VALUES (?, ?, ?, ?, ?, ?)");

    for (int64_t n = integer(); n > 0; n--) {
        int64_t id = integer(), len = integer();
        std::string name((const char *)bytes.data() + p, (size_t)len);

        p += (size_t)len;
        int64_t indoors = integer();

        ins.reset();
        ins.bind(1, id).bind(2, name).bind(3, indoors);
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
        for (int64_t season = 0; season < SEASONS; season++) {
            for (int64_t entry = 0, n2 = integer(); entry < n2; entry++) {
                int64_t weight = integer(), lo = integer(), hi = integer();

                clim.reset();
                clim.bind(1, id).bind(2, season).bind(3, entry).bind(4, weight).bind(5, lo).bind(6, hi);
                if (!clim.run()) {
                    return false;
                }
                for (int64_t k = integer(); k > 0; k--) {
                    int64_t kind = integer(), from = integer(), to = integer();

                    climfx.reset();
                    climfx.bind(1, id).bind(2, season).bind(3, entry).bind(4, std::string(zone_effect_name((int)kind)));
                    climfx.bind(5, from).bind(6, to);
                    if (!climfx.run()) {
                        return false;
                    }
                }
            }
        }
    }
    return true;
}

std::vector<unsigned char> encode_ground(const std::vector<ZoneGround *> &grounds)
{
    std::vector<unsigned char> b;
    int64_t rows = 0;

    for (const ZoneGround *g : grounds) {
        for (const auto &kv : g->state()) {
            rows += kv.second > 0;
        }
    }
    put_int(b, rows);
    for (const ZoneGround *g : grounds) {
        for (const auto &kv : g->state()) {
            if (kv.second > 0) {
                put_int(b, kv.first);
                put_int(b, g->told_as());
                put_int(b, kv.second);
            }
        }
    }
    return b;
}

bool write_ground(Db &db, const std::vector<unsigned char> &bytes)
{
    size_t p = 0;
    auto integer = [&]() {
        int64_t v;

        memcpy(&v, bytes.data() + p, sizeof(v));
        p += sizeof(v);
        return v;
    };

    if (!db.exec("DELETE FROM zone_ground")) {
        return false;
    }
    Stmt ins(db, "INSERT INTO zone_ground (zone, kind, milli) VALUES (?, ?, ?)");

    for (int64_t n = integer(); n > 0; n--) {
        int64_t zone = integer(), kind = integer(), milli = integer();

        ins.reset();
        ins.bind(1, zone).bind(2, kind).bind(3, milli);
        if (!ins.run()) {
            return false;
        }
    }
    return true;
}

std::vector<unsigned char> encode_weather(const Weather &weather)
{
    std::vector<unsigned char> rows, b;
    int64_t count = 0;

    for (const auto &z : weather.state()) {
        std::map<int, std::pair<int, int>> kinds; /* kind -> milli, target */

        for (const auto &t : z.second.target) {
            kinds[t.first].second = t.second;
        }
        for (const auto &m : z.second.milli) {
            kinds[m.first].first = m.second;
        }
        if (kinds.empty()) {
            kinds[0] = {0, 0}; /* weather with no effect: clear until it ends */
        }
        for (const auto &k : kinds) {
            put_int(rows, z.first);
            put_int(rows, k.first);
            put_int(rows, k.second.first);
            put_int(rows, k.second.second);
            put_int(rows, z.second.remaining);
            count++;
        }
    }
    put_int(b, count);
    b.insert(b.end(), rows.begin(), rows.end());
    return b;
}

bool write_weather(Db &db, const std::vector<unsigned char> &bytes)
{
    size_t p = 0;
    auto integer = [&]() {
        int64_t v;

        memcpy(&v, bytes.data() + p, sizeof(v));
        p += sizeof(v);
        return v;
    };

    if (!db.exec("DELETE FROM zone_weather")) {
        return false;
    }
    Stmt ins(db, "INSERT INTO zone_weather (zone, kind, milli, target, remaining) VALUES (?, ?, ?, ?, ?)");

    for (int64_t n = integer(); n > 0; n--) {
        int64_t zone = integer(), kind = integer(), milli = integer(), target = integer(), remaining = integer();

        ins.reset();
        ins.bind(1, zone).bind(2, kind).bind(3, milli).bind(4, target).bind(5, remaining);
        if (!ins.run()) {
            return false;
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
    Stmt st(db, "SELECT id, name, indoors FROM zones ORDER BY id");

    while (st.step()) {
        Zone z;

        z.id = st.integer(0);
        z.name = st.text(1);
        z.indoors = st.integer(2) != 0;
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
    Stmt clim(db, "SELECT zone, season, weight, hours_lo, hours_hi FROM zone_climate ORDER BY zone, season, entry");

    while (clim.step()) {
        Zone *z = nullptr;

        for (Zone &c : loaded.list) {
            z = c.id == clim.integer(0) ? &c : z;
        }
        if (!z) {
            return -1;
        }
        WeatherSpell w;

        w.weight = (int)clim.integer(2);
        w.hours_lo = (int)clim.integer(3);
        w.hours_hi = (int)clim.integer(4);
        z->climate[(size_t)clim.integer(1)].push_back(std::move(w));
    }
    if (clim.failed()) {
        return -1;
    }
    Stmt fx(db,
            "SELECT zone, season, entry, kind, lo, hi FROM zone_climate_effects ORDER BY zone, season, entry, kind");

    while (fx.step()) {
        int kind = zone_effect_kind(fx.text(3));
        Zone *z = nullptr;

        for (Zone &c : loaded.list) {
            z = c.id == fx.integer(0) ? &c : z;
        }
        if (!z || !kind || (size_t)fx.integer(2) >= z->climate[(size_t)fx.integer(1)].size()) {
            xlog("ERROR: database %s: zone_climate_effects: zone %d, kind '%s' is not known", db.path().c_str(),
                 (int)fx.integer(0), fx.text(3).c_str());
            return -1;
        }
        z->climate[(size_t)fx.integer(1)][(size_t)fx.integer(2)].effects.push_back(
                {kind, (int)fx.integer(4), (int)fx.integer(5)});
    }
    if (fx.failed()) {
        return -1;
    }
    for (Zone &z : loaded.list) {
        for (std::vector<WeatherSpell> &list : z.climate) {
            for (WeatherSpell &w : list) {
                std::sort(w.effects.begin(), w.effects.end(),
                          [](const SpellEffect &a, const SpellEffect &b) { return a.kind < b.kind; });
            }
        }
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

ZoneGroundTable::ZoneGroundTable(std::vector<ZoneGround *> grounds)
    : grounds_(std::move(grounds)), copy_(encode_ground(grounds_))
{}

bool ZoneGroundTable::save_all(Db &db)
{
    copy_ = encode_ground(grounds_);
    return write_ground(db, copy_);
}

int ZoneGroundTable::load_all(Db &db, size_t *rows)
{
    Stmt st(db, "SELECT zone, kind, milli FROM zone_ground");
    std::vector<std::map<int, int>> loaded(grounds_.size());
    size_t n = 0;

    while (st.step()) {
        for (size_t i = 0; i < grounds_.size(); i++) {
            if (grounds_[i]->told_as() == (int)st.integer(1)) {
                loaded[i][(int)st.integer(0)] = (int)st.integer(2);
                n++;
            }
        }
    }
    if (st.failed()) {
        return -1;
    }
    if (n == 0) {
        return 0;
    }
    for (size_t i = 0; i < grounds_.size(); i++) {
        grounds_[i]->restore(std::move(loaded[i]));
    }
    copy_ = encode_ground(grounds_);
    if (rows) {
        *rows = n;
    }
    return 1;
}

size_t ZoneGroundTable::diff(std::vector<Change> &out)
{
    std::vector<unsigned char> now = encode_ground(grounds_);

    if (now == copy_) {
        return 0;
    }
    copy_ = now;
    out.push_back({this, 0, std::move(now)});
    return 1;
}

bool ZoneGroundTable::write(Db &db, const Change *begin, const Change *end) const
{
    for (const Change *c = begin; c < end; c++) {
        if (!write_ground(db, c->bytes)) {
            return false;
        }
    }
    return true;
}

WeatherTable::WeatherTable(Weather &weather) : weather_(weather), copy_(encode_weather(weather))
{}

bool WeatherTable::save_all(Db &db)
{
    copy_ = encode_weather(weather_);
    return write_weather(db, copy_);
}

int WeatherTable::load_all(Db &db, size_t *rows)
{
    Stmt st(db, "SELECT zone, kind, milli, target, remaining FROM zone_weather");
    std::map<int, Weather::State> loaded;
    size_t n = 0;

    while (st.step()) {
        Weather::State &s = loaded[(int)st.integer(0)];
        const int kind = (int)st.integer(1);

        if (kind) {
            s.milli[kind] = (int)st.integer(2);
            if (st.integer(3) > 0) {
                s.target[kind] = (int)st.integer(3);
            }
        }
        s.remaining = (int)st.integer(4);
        n++;
    }
    if (st.failed()) {
        return -1;
    }
    if (n == 0) {
        return 0;
    }
    weather_.restore(std::move(loaded));
    copy_ = encode_weather(weather_);
    if (rows) {
        *rows = n;
    }
    return 1;
}

size_t WeatherTable::diff(std::vector<Change> &out)
{
    std::vector<unsigned char> now = encode_weather(weather_);

    if (now == copy_) {
        return 0;
    }
    copy_ = now;
    out.push_back({this, 0, std::move(now)});
    return 1;
}

bool WeatherTable::write(Db &db, const Change *begin, const Change *end) const
{
    for (const Change *c = begin; c < end; c++) {
        if (!write_weather(db, c->bytes)) {
            return false;
        }
    }
    return true;
}
