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
