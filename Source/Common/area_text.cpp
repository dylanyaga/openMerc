/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "Common/area_text.h"

#include "Common/areas.h"

std::vector<Area> default_areas()
{
    std::vector<Area> out;

    for (const AreaDef &a : areas) {
        out.push_back({a.x1, a.y1, a.x2, a.y2, a.name, a.flag});
    }
    return out;
}

std::string areas_toml(const std::vector<Area> &list)
{
    std::string t = "# the map's named areas, in the order a character is told them: [x from, y from, x to, y to, "
                    "\"name\", how]\n"
                    "# how: 0 = \"in Aston\", 1 = \"in the Temple\", 2 = \"on Temple Street\", 3 = \"at the Gate\"\n"
                    "areas = [\n";

    for (const Area &a : list) {
        t += "  [" + std::to_string(a.x1) + ", " + std::to_string(a.y1) + ", " + std::to_string(a.x2) + ", " +
             std::to_string(a.y2) + ", " + toml_quote((const unsigned char *)a.name.data(), a.name.size()) + ", " +
             std::to_string(a.flag) + "],\n";
    }
    return t + "]\n";
}

bool areas_from_toml(const TomlTable &t, int size, std::vector<Area> &out, std::string &err)
{
    out.clear();
    if (t.size() != 1 || t[0].first != "areas" || t[0].second.type != TomlValue::Type::array) {
        err = "only areas = [[x from, y from, x to, y to, \"name\", how], ...]";
        return false;
    }
    for (const TomlValue &row : t[0].second.array) {
        Area a;
        bool ok = row.type == TomlValue::Type::array && row.array.size() == 6 &&
                  row.array[4].type == TomlValue::Type::string;

        for (int i = 0; ok && i < 4; i++) {
            ok = row.array[(size_t)i].type == TomlValue::Type::integer;
        }
        ok = ok && row.array[5].type == TomlValue::Type::integer;
        if (!ok) {
            err = "areas: every row is [x from, y from, x to, y to, \"name\", how]";
            return false;
        }
        a.x1 = (int)row.array[0].integer;
        a.y1 = (int)row.array[1].integer;
        a.x2 = (int)row.array[2].integer;
        a.y2 = (int)row.array[3].integer;
        a.name = row.array[4].string;
        a.flag = (int)row.array[5].integer;
        const std::string what = "area \"" + a.name + "\": ";

        if (a.x1 < 0 || a.y1 < 0 || a.x2 >= size || a.y2 >= size || a.x1 > a.x2 || a.y1 > a.y2) {
            err = what + "the corners must lie on the map, from the top left to the bottom right";
            return false;
        }
        if (a.name.empty() || a.name.size() > AREA_NAME_MAX) {
            err = what + "a name of 1 to " + std::to_string(AREA_NAME_MAX) + " bytes is needed";
            return false;
        }
        if (a.flag < 0 || a.flag >= AREA_HOWS) {
            err = what + "how is 0..3";
            return false;
        }
        out.push_back(std::move(a));
    }
    return true;
}
