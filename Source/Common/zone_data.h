/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The weather zones as content holds them (Server/content/zones, one file each): what each zone number painted on the map
   stands for. A zone has a name and a list of effects, each a kind from the table below and a strength in percent
   (0 = none, 100 = the most the client draws): the fog that normally lies over the forest is {ZE_FOG, 60}. A zone
   has at most one effect of each kind, in kind order. A new kind is a number in zone_effects.h, a row in the table
   and its drawing in the client; the numbers are what the protocol sends, the names what content and world.db
   hold. A zone file may also hold a seasonal climate. Shared by the server and Studio (zone_text.h reads and
   writes the files). */
#pragma once

#include <array>
#include <string>
#include <vector>
#include "Common/zone_effects.h"

enum class Season {
    spring,
    summer,
    autumn,
    winter
};
inline constexpr int SEASONS = 4;

inline constexpr const char *season_name(Season s)
{
    return s == Season::spring ? "spring" : s == Season::summer ? "summer" : s == Season::autumn ? "autumn" : "winter";
}

struct ZoneEffectName {
    int kind;
    const char *name;
};

inline constexpr ZoneEffectName zone_effect_names[] = {
        {ZE_FOG, "fog"},   {ZE_CLOUDS, "clouds"}, {ZE_RAIN, "rain"},
        {ZE_SNOW, "snow"}, {ZE_ASH, "ash"},       {ZE_DUST, "dust"},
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
    /* the weather the zone picks from, by Season: no entry = no weather of its own */
    std::array<std::vector<WeatherSpell>, SEASONS> climate;
    bool indoors = false; /* its weather also reaches roofed (indoor) tiles: a dungeon with falling ash */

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
