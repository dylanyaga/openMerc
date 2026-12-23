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
#include <array>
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

void encode(const Zones &zones, ByteWriter &out)
{
    out.integer((int64_t)zones.list.size());
    for (const Zone &z : zones.list) {
        out.integer(z.id);
        out.text(z.name);
        out.integer(z.indoors ? 1 : 0);
        out.integer((int64_t)z.effects.size());
        for (const ZoneEffect &e : z.effects) {
            out.integer(e.kind);
            out.integer(e.strength);
        }
        for (const std::vector<WeatherSpell> &list : z.climate) {
            out.integer((int64_t)list.size());
            for (const WeatherSpell &w : list) {
                out.integer(w.weight);
                out.integer(w.hours_lo);
                out.integer(w.hours_hi);
                out.integer((int64_t)w.effects.size());
                for (const SpellEffect &e : w.effects) {
                    out.integer(e.kind);
                    out.integer(e.lo);
                    out.integer(e.hi);
                }
            }
        }
    }
}

bool write_zones(Db &db, ByteReader in)
{
    if (!db.exec("DELETE FROM zone_climate_effects; DELETE FROM zone_climate; DELETE FROM zone_effects; DELETE FROM "
                 "zones")) {
        return false;
    }
    Stmt ins(db, "INSERT INTO zones (id, name, indoors) VALUES (?, ?, ?)");
    Stmt eff(db, "INSERT INTO zone_effects (zone, kind, strength) VALUES (?, ?, ?)");
    Stmt clim(db,
              "INSERT INTO zone_climate (zone, season, entry, weight, hours_lo, hours_hi) VALUES (?, ?, ?, ?, ?, ?)");
    Stmt climfx(db, "INSERT INTO zone_climate_effects (zone, season, entry, kind, lo, hi) VALUES (?, ?, ?, ?, ?, ?)");

    for (int64_t n = in.integer(); n > 0; n--) {
        int64_t id = in.integer();
        std::string name = in.text();
        int64_t indoors = in.integer();

        ins.reset();
        ins.bind(1, id).bind(2, name).bind(3, indoors);
        if (!ins.run()) {
            return false;
        }
        for (int64_t k = in.integer(); k > 0; k--) {
            int64_t kind = in.integer(), strength = in.integer();

            eff.reset();
            eff.bind(1, id).bind(2, std::string(zone_effect_name((int)kind))).bind(3, strength);
            if (!eff.run()) {
                return false;
            }
        }
        for (int64_t season = 0; season < SEASONS; season++) {
            for (int64_t entry = 0, n2 = in.integer(); entry < n2; entry++) {
                int64_t weight = in.integer(), lo = in.integer(), hi = in.integer();

                clim.reset();
                clim.bind(1, id).bind(2, season).bind(3, entry).bind(4, weight).bind(5, lo).bind(6, hi);
                if (!clim.run()) {
                    return false;
                }
                for (int64_t k = in.integer(); k > 0; k--) {
                    int64_t kind = in.integer(), from = in.integer(), to = in.integer();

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

void encode_ground(const std::vector<ZoneGround *> &grounds, ByteWriter &out)
{
    int64_t rows = 0;

    for (const ZoneGround *g : grounds) {
        for (const auto &kv : g->state()) {
            rows += kv.second > 0;
        }
    }
    out.integer(rows);
    for (const ZoneGround *g : grounds) {
        for (const auto &kv : g->state()) {
            if (kv.second > 0) {
                out.integer(kv.first);
                out.integer(g->told_as());
                out.integer(kv.second);
            }
        }
    }
}

bool write_ground(Db &db, ByteReader in)
{
    if (!db.exec("DELETE FROM zone_ground")) {
        return false;
    }
    Stmt ins(db, "INSERT INTO zone_ground (zone, kind, milli) VALUES (?, ?, ?)");

    for (int64_t n = in.integer(); n > 0; n--) {
        int64_t zone = in.integer(), kind = in.integer(), milli = in.integer();

        ins.reset();
        ins.bind(1, zone).bind(2, kind).bind(3, milli);
        if (!ins.run()) {
            return false;
        }
    }
    return true;
}

void encode_weather(const Weather &weather, ByteWriter &out)
{
    std::vector<std::array<int64_t, 5>> rows;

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
            rows.push_back({z.first, k.first, k.second.first, k.second.second, z.second.remaining});
        }
    }
    out.integer((int64_t)rows.size());
    for (const auto &row : rows) {
        for (int64_t v : row) {
            out.integer(v);
        }
    }
}

bool write_weather(Db &db, ByteReader in)
{
    if (!db.exec("DELETE FROM zone_weather")) {
        return false;
    }
    Stmt ins(db, "INSERT INTO zone_weather (zone, kind, milli, target, remaining) VALUES (?, ?, ?, ?, ?)");

    for (int64_t n = in.integer(); n > 0; n--) {
        int64_t zone = in.integer(), kind = in.integer(), milli = in.integer(), target = in.integer(),
                remaining = in.integer();

        ins.reset();
        ins.bind(1, zone).bind(2, kind).bind(3, milli).bind(4, target).bind(5, remaining);
        if (!ins.run()) {
            return false;
        }
    }
    return true;
}

Zone *zone_of(Zones &zones, int id)
{
    for (Zone &z : zones.list) {
        if (z.id == id) {
            return &z;
        }
    }
    return nullptr;
}

int load(Zones &zones, Db &db, size_t &rows)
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
        Zone *z = zone_of(loaded, eff.integer(0));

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
        Zone *z = zone_of(loaded, clim.integer(0));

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
        Zone *z = zone_of(loaded, fx.integer(0));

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
    zones = std::move(loaded);
    rows = zones.list.size();
    return 1;
}

int load_ground(const std::vector<ZoneGround *> &grounds, Db &db, size_t &rows)
{
    Stmt st(db, "SELECT zone, kind, milli FROM zone_ground");
    std::vector<std::map<int, int>> loaded(grounds.size());
    size_t n = 0;

    while (st.step()) {
        for (size_t i = 0; i < grounds.size(); i++) {
            if (grounds[i]->told_as() == (int)st.integer(1)) {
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
    for (size_t i = 0; i < grounds.size(); i++) {
        grounds[i]->restore(std::move(loaded[i]));
    }
    rows = n;
    return 1;
}

int load_weather(Weather &weather, Db &db, size_t &rows)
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
    weather.restore(std::move(loaded));
    rows = n;
    return 1;
}

} // namespace

EncodedTable zones_table(Zones &zones)
{
    return EncodedTable({.name = "zones",
                         .encode = [&zones](ByteWriter &out) { encode(zones, out); },
                         .write = write_zones,
                         .load = [&zones](Db &db, size_t &rows) { return load(zones, db, rows); }});
}

EncodedTable zone_ground_table(const std::vector<ZoneGround *> &grounds)
{
    return EncodedTable({.name = "zone_ground",
                         .encode = [grounds](ByteWriter &out) { encode_ground(grounds, out); },
                         .write = write_ground,
                         .load = [grounds](Db &db, size_t &rows) { return load_ground(grounds, db, rows); }});
}

EncodedTable weather_table(Weather &weather)
{
    return EncodedTable({.name = "zone_weather",
                         .encode = [&weather](ByteWriter &out) { encode_weather(weather, out); },
                         .write = write_weather,
                         .load = [&weather](Db &db, size_t &rows) { return load_weather(weather, db, rows); }});
}
