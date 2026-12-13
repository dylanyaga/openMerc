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

#include <cstring>
#include <map>
#include <string>
#include <vector>

#include "Common/zone_effects.h"

struct ZoneEffectName {
    int kind;
    const char *name;
};

inline constexpr ZoneEffectName zone_effect_names[] = {
        {ZE_FOG, "fog"},
        {ZE_CLOUDS, "clouds"},
        {ZE_RAIN, "rain"},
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

struct Zone {
    int id = 0; /* 1..65535, the number painted on the map */
    std::string name;
    std::vector<ZoneEffect> effects; /* by kind, one of each */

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

/* How wet the ground of each zone is, 0..100: a state, not content. It rises while rain falls over the zone and
   dries slowly after (advance(), once a second); version() counts the changes of a whole percent, so a client is
   told again when it moves. It is told as the zone's ZE_WET strength. Not stored: a restart starts dry. */
class ZoneWetness {
  public:
    static constexpr int RISE =
            10; /* thousandths of a percent a second, per percent of rain (rain 100: 100 s to wet) */
    static constexpr int DRY = 150; /* thousandths of a percent a second the ground dries (about 11 minutes) */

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
        for (const Zone &z : zones) {
            const ZoneEffect *rain = z.effect(ZE_RAIN);
            int &m = milli_[z.id];
            const int before = m / 1000;

            m = rain && rain->strength > 0 ? m + rain->strength * RISE : m - DRY;
            m = m < 0 ? 0 : m > 100000 ? 100000 : m;
            version_ += m / 1000 != before;
        }
    }
    void clear()
    {
        milli_.clear();
        version_++;
    }

  private:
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
