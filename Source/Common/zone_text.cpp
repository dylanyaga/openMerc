/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "Common/zone_text.h"

#include <algorithm>
#include "Common/content_text.h"

/* A season's weather in a zone file: a list of [weight, hours from, hours to, ["kind", from, to]...]. The text
   of what is wrong, or nullptr. */
static const char *parse_climate(const TomlValue &list, std::vector<WeatherSpell> &out)
{
    auto whole = [](const TomlValue &v, long long lo, long long hi) {
        return v.type == TomlValue::Type::integer && v.integer >= lo && v.integer <= hi;
    };

    if (list.type != TomlValue::Type::array) {
        return "a season: a list of [weight, hours from, hours to, [\"kind\", from, to]...]";
    }
    for (const TomlValue &row : list.array) {
        WeatherSpell w;

        if (row.type != TomlValue::Type::array || row.array.size() < 3 || !whole(row.array[0], 1, 1000) ||
            !whole(row.array[1], 1, 240) || !whole(row.array[2], row.array[1].integer, 240)) {
            return "a weather: [weight 1..1000, hours from 1..240, hours to, [\"kind\", from, to]...]";
        }
        w.weight = (int)row.array[0].integer;
        w.hours_lo = (int)row.array[1].integer;
        w.hours_hi = (int)row.array[2].integer;
        for (size_t i = 3; i < row.array.size(); i++) {
            const TomlValue &e = row.array[i];
            int kind = e.type == TomlValue::Type::array && e.array.size() == 3 &&
                                       e.array[0].type == TomlValue::Type::string
                               ? zone_effect_kind(e.array[0].string)
                               : 0;

            if (!kind || !whole(e.array[1], 0, 100) || !whole(e.array[2], e.array[1].integer, 100)) {
                return "a weather's effect: [\"kind\", from, to] with a known kind and 0 <= from <= to <= 100";
            }
            for (const SpellEffect &x : w.effects) {
                if (x.kind == kind) {
                    return "a weather's effect: a kind twice";
                }
            }
            w.effects.push_back({kind, (int)e.array[1].integer, (int)e.array[2].integer});
        }
        std::sort(w.effects.begin(), w.effects.end(),
                  [](const SpellEffect &a, const SpellEffect &b) { return a.kind < b.kind; });
        out.push_back(std::move(w));
    }
    return nullptr;
}

std::string zone_toml(const Zone &z)
{
    std::string text = "# weather zone " + std::to_string(z.id) +
                       "; effects = [kind, strength in percent] are always there; kinds: fog, clouds, rain, "
                       "snow;\n# spring/summer/autumn/winter = [weight, hours from, hours to, [kind, from, to]...] "
                       "per weather the zone may have\n# (a game hour is 200 real seconds; a weather with no "
                       "effects is clear skies)\nname = " +
                       toml_quote((const unsigned char *)z.name.data(), z.name.size()) + "\n";

    if (z.indoors) {
        text += "indoors = 1\n";
    }

    if (!z.effects.empty()) {
        text += "effects = [\n";
        for (const ZoneEffect &e : z.effects) {
            text += std::string("  [\"") + zone_effect_name(e.kind) + "\", " + std::to_string(e.strength) + "],\n";
        }
        text += "]\n";
    }
    for (int sn = 0; sn < SEASONS; sn++) {
        const std::vector<WeatherSpell> &list = z.climate[(size_t)sn];

        if (list.empty()) {
            continue;
        }
        text += std::string(season_name((Season)sn)) + " = [\n";
        for (const WeatherSpell &w : list) {
            text += "  [" + std::to_string(w.weight) + ", " + std::to_string(w.hours_lo) + ", " +
                    std::to_string(w.hours_hi);
            for (const SpellEffect &e : w.effects) {
                text += std::string(", [\"") + zone_effect_name(e.kind) + "\", " + std::to_string(e.lo) + ", " +
                        std::to_string(e.hi) + "]";
            }
            text += "],\n";
        }
        text += "]\n";
    }
    return text;
}

bool zone_from_toml(const TomlTable &t, int id, Zone &z, std::string &err)
{
    const char *why = nullptr;
    const TomlValue *name = nullptr, *effects = nullptr, *indoors = nullptr;

    z = Zone();
    z.id = id;
    if (id <= 0 || id > 65535) {
        why = "number out of range (1..65535)";
    } else {
        name = toml_find(t, "name");
        effects = toml_find(t, "effects");
        indoors = toml_find(t, "indoors");
        size_t known = (name ? 1u : 0u) + (effects ? 1u : 0u) + (indoors ? 1u : 0u);

        for (int sn = 0; sn < SEASONS; sn++) {
            known += toml_find(t, season_name((Season)sn)) ? 1u : 0u;
        }
        if (t.size() != known) {
            why = "only name, indoors, effects and the seasons' weather (spring, summer, autumn, winter)";
        } else if (!name || name->type != TomlValue::Type::string || name->string.empty()) {
            why = "name: a text is needed";
        } else if (effects && effects->type != TomlValue::Type::array) {
            why = "effects: a list of [kind, strength]";
        } else if (indoors &&
                   (indoors->type != TomlValue::Type::integer || indoors->integer < 0 || indoors->integer > 1)) {
            why = "indoors: 0 or 1";
        }
    }
    for (size_t i = 0; !why && effects && i < effects->array.size(); i++) {
        const TomlValue &row = effects->array[i];
        int kind = row.type == TomlValue::Type::array && row.array.size() == 2 &&
                                   row.array[0].type == TomlValue::Type::string
                           ? zone_effect_kind(row.array[0].string)
                           : 0;

        if (!kind) {
            why = "effects: each is [\"kind\", strength] with a known kind (fog, clouds, rain, snow, ash, dust)";
        } else if (row.array[1].type != TomlValue::Type::integer || row.array[1].integer < 0 ||
                   row.array[1].integer > 100) {
            why = "effects: the strength is a number from 0 to 100";
        } else if (z.effect(kind)) {
            why = "effects: a kind twice";
        } else {
            z.effects.push_back({kind, (int)row.array[1].integer});
        }
    }
    for (int sn = 0; !why && sn < SEASONS; sn++) {
        const TomlValue *list = toml_find(t, season_name((Season)sn));

        if (list) {
            why = parse_climate(*list, z.climate[(size_t)sn]);
        }
    }
    if (why) {
        err = why;
        return false;
    }
    std::sort(z.effects.begin(), z.effects.end(),
              [](const ZoneEffect &a, const ZoneEffect &b) { return a.kind < b.kind; });
    z.name = name->string;
    z.indoors = indoors && indoors->integer == 1;
    return true;
}

std::string zone_file_name(const Zone &z)
{
    return content_file_name(5, z.id, z.name);
}
