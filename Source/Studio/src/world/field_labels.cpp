/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "world/field_labels.h"

#include "Common/labels.h"
#include "Common/skill_table.h"
#include "world/record_file.h"

namespace {

std::string text_or_empty(const char *s)
{
    return s ? s : "";
}

std::string without_prefix(const char *name, const char *prefix)
{
    std::string s = text_or_empty(name);
    const std::string p = prefix;

    if (s.compare(0, p.size(), p) == 0) {
        s = s.substr(p.size());
    }
    for (char &c : s) {
        c = (char)std::tolower((unsigned char)c);
    }
    return s;
}

const DriverInfo *find_driver(int driver)
{
    for (int i = 0; i < driver_info_count; i++) {
        if (driver_info[i].driver == driver) {
            return &driver_info[i];
        }
    }
    return nullptr;
}

} // namespace

std::string driver_title(int driver)
{
    const DriverInfo *d = find_driver(driver);

    if (!d) {
        return "";
    }
    return without_prefix(d->name, "IDR_") + (d->note && *d->note ? ": " + std::string(d->note) : "");
}

std::vector<std::string> field_labels(RecordKind kind, const std::string &key, const TomlTable &record, size_t count)
{
    std::vector<std::string> out(count);
    auto fill = [&](const char *const *names, size_t n) {
        for (size_t i = 0; i < count && i < n; i++) {
            out[i] = text_or_empty(names[i]);
        }
    };

    if (key == "attrib") { /* rows: braveness .. strength */
        fill(label_attrib, MAXATTRIB);
    } else if (key == "skill") { /* rows: the 50 skills */
        for (size_t i = 0; i < count && i < (size_t)MAXSKILL; i++) {
            out[i] = skill_table[i].name;
        }
    } else if (kind == RecordKind::Character && key == "worn") {
        fill(label_worn, MAXWORN);
    } else if (kind == RecordKind::Item && key == "data") {
        const DriverInfo *d = find_driver((int)table_int(record, "driver"));

        for (int i = 0; d && i < d->slot_count; i++) {
            const DriverSlot &s = d->slots[i];

            if (s.slot >= 0 && (size_t)s.slot < count) {
                out[(size_t)s.slot] =
                        without_prefix(s.name, "IDD_") + (s.note && *s.note ? ": " + std::string(s.note) : "");
            }
        }
        for (int i = 0; i < driver_general_slot_count; i++) {
            const GeneralSlot &g = driver_general_slots[i];

            if (g.slot >= 0 && (size_t)g.slot < count && out[(size_t)g.slot].empty()) {
                out[(size_t)g.slot] = "(" + text_or_empty(g.applies) + ") " + without_prefix(g.name, "IDD_") +
                                      (g.note && *g.note ? ": " + std::string(g.note) : "");
            }
        }
    }
    return out;
}

std::vector<std::string> field_columns(RecordKind kind, const std::string &key, size_t count)
{
    const bool stat = key == "attrib" || key == "skill" || key == "hp" || key == "endurance" || key == "mana";
    /* an item's pairs: by whether it is active (torch lit, door open), Server/src/core/data.h struct item */
    const bool pair = key == "light" || key == "sprite" || key == "status" || key == "max_age" || key == "armor" ||
                      key == "weapon" || key == "gethit_dam";
    std::vector<std::string> columns;

    if (stat && kind == RecordKind::Item) {
        columns = {"worn", "active", "needed"}; /* IB_* */
    } else if (stat) {
        columns = {"bare", "preset", "max", "diff.", "total"}; /* Common/sizes.h ST_* */
    } else if (pair && kind == RecordKind::Item) {
        columns = {"inactive", "active"};
    }
    return count == columns.size() ? columns : std::vector<std::string>{};
}

std::string slot_noun(const std::string &key)
{
    static const std::pair<const char *, const char *> NOUNS[] = {
            {"npc_attack_groups", "attack group"},
            {"npc_lights_to_keep", "light to keep lit"},
            {"npc_doors_to_close", "door to close"},
            {"npc_patrol_stops", "patrol stop"},
            {"state_talked_to", "talked to"},
            {"stunrun_hurt", "hurt by"},
            {"data", "slot"},
    };

    for (const auto &[k, noun] : NOUNS) {
        if (key == k) {
            return noun;
        }
    }
    return "value";
}
