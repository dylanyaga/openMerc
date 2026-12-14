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
 * The weather zones: what each zone number painted on the map (struct map's
 * zone, 0 = none) stands for (game().zones). They are content: the TOML files in
 * content/zones/ (storage/content.cpp), loaded into world.db's zone tables
 * (storage/db/zones_db.h), from there into this at start-up.
 *
 * A zone has a name and a list of effects, each a kind from the table below
 * and a strength in percent (0 = none, 100 = the most the client draws): the
 * fog that normally lies over the forest is {ZE_FOG, 60}. A zone has at most
 * one effect of each kind, in kind order. A new kind is a row in the table
 * and its drawing in the client; the numbers are what the protocol sends,
 * the names what content and world.db hold.
 */
#ifndef OPENMERC_ZONES_H
#define OPENMERC_ZONES_H

#include <array>
#include <cstring>
#include <map>
#include <string>
#include <vector>

#include "Common/zone_effects.h"
#include "game/world/calendar.h"

struct ZoneEffectName {
    int kind;
    const char *name;
};

inline constexpr ZoneEffectName zone_effect_names[] = {
        {ZE_FOG, "fog"},
        {ZE_CLOUDS, "clouds"},
        {ZE_RAIN, "rain"},
        {ZE_SNOW, "snow"},
};

/* the name of a kind ("" when there is none) and the kind of a name (0 when there is none) */
inline const char *zone_effect_name(int kind)
{
    for (const ZoneEffectName &e : zone_effect_names) {
        if (e.kind == kind) {
            return e.name;
        }
    }
    return "";
}

inline int zone_effect_kind(const std::string &name)
{
    for (const ZoneEffectName &e : zone_effect_names) {
        if (name == e.name) {
            return e.kind;
        }
    }
    return 0;
}

struct ZoneEffect {
    int kind = 0;     /* ZE_* */
    int strength = 0; /* 0..100 */

    bool operator==(const ZoneEffect &) const = default;
};

/* what a spell of weather lays over a zone: a kind and the strength it gets, drawn from lo..hi percent when the
   spell starts */
struct SpellEffect {
    int kind = 0; /* ZE_* */
    int lo = 0, hi = 0;
    bool operator==(const SpellEffect &) const = default;
};

/* one kind of weather a zone can have in a season (an empty effects list is clear weather): it is picked with a
   chance of weight among the season's, and lasts hours_lo..hours_hi game hours (a game hour is 200 real seconds) */
struct WeatherSpell {
    int weight = 1;
    int hours_lo = 1, hours_hi = 1;
    std::vector<SpellEffect> effects; /* by kind, one of each */
    bool operator==(const WeatherSpell &) const = default;
};

struct Zone {
    int id = 0; /* 1..65535, the number painted on the map */
    std::string name;
    std::vector<ZoneEffect> effects; /* always there, by kind, one of each */
    /* the weather the zone picks from, by Season (game/world/calendar.h): no entry = no weather of its own */
    std::array<std::vector<WeatherSpell>, SEASONS> climate;

    /* the effect of this kind, or nullptr */
    const ZoneEffect *effect(int kind) const
    {
        for (const ZoneEffect &e : effects) {
            if (e.kind == kind) {
                return &e;
            }
        }
        return nullptr;
    }

    bool operator==(const Zone &) const = default;
};

/* How much the ground of each zone has taken of a falling effect, 0..100: a state, not content. It rises while the
   effect (rain, snow) falls over the zone and falls slowly after (advance(), once a second); version() counts the
   changes of a whole percent, so a client is told again when it moves. It is told as a strength of its own kind
   (ZE_WET for the wet ground, ZE_SNOWCOVER for the snow on it). Stored in world.db (ZoneGroundTable), so a restart keeps it. */
class ZoneGround {
  public:
    /* thousandths of a percent a second, per percent of the effect, and thousandths a second it goes away */
    ZoneGround(int source, int told_as, int rise, int fall)
        : source_(source), told_as_(told_as), rise_(rise), fall_(fall)
    {}

    int source() const /* the effect that fills it */
    {
        return source_;
    }
    int told_as() const /* the kind its percent is told as */
    {
        return told_as_;
    }
    int percent(int zone) const
    {
        auto it = milli_.find(zone);

        return it == milli_.end() ? 0 : it->second / 1000;
    }
    unsigned version() const
    {
        return version_;
    }
    void advance(const std::vector<Zone> &zones)
    {
        advance(zones, [](const Zone &z, int kind) {
            const ZoneEffect *e = z.effect(kind);

            return e ? e->strength : 0;
        });
    }
    /* strength_of(zone, kind): the strength (percent) the zone has now, so a spell of weather fills the ground too */
    template <typename F> void advance(const std::vector<Zone> &zones, F strength_of)
    {
        for (const Zone &z : zones) {
            const int fills = strength_of(z, source_);
            int &m = milli_[z.id];
            const int before = m / 1000;

            m = fills > 0 ? m + fills * rise_ : m - fall_;
            m = m < 0 ? 0 : m > 100000 ? 100000 : m;
            version_ += m / 1000 != before;
        }
    }
    void clear()
    {
        milli_.clear();
        version_++;
    }
    /* the state as it is stored: zone number -> thousandths of a percent (storage/db/zones_db.cpp) */
    const std::map<int, int> &state() const
    {
        return milli_;
    }
    void restore(std::map<int, int> milli)
    {
        milli_ = std::move(milli);
        version_++;
    }

  private:
    int source_, told_as_, rise_, fall_;
    std::map<int, int> milli_;
    unsigned version_ = 0;
};

class Zones {
  public:
    std::vector<Zone> list; /* by id */

    /* the zone with this number, or nullptr (a number painted on the map may have no row) */
    const Zone *find(int id) const
    {
        for (const Zone &z : list) {
            if (z.id == id) {
                return &z;
            }
        }
        return nullptr;
    }

    bool operator==(const Zones &) const = default;
};

#endif
