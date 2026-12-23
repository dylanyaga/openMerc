/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
/* What History has to write: the names of the files, and writing them all or none (save_plan.h). */
#include "edit/history.h"

#include <filesystem>
#include <functional>
#include "Common/area_text.h"
#include "Common/content_text.h"
#include "Common/placed_item.h"
#include "Common/placed_npc.h"
#include "Common/zone_text.h"
#include "edit/save_plan.h"
#include "world/chunk_writer.h"
#include "world/record_file.h"
#include "world/template_names.h"

namespace {

namespace fs = std::filesystem;

/* the files of one save, and what changes in the map once they are down */
struct Plan {
    std::vector<FileOp> ops;
    std::vector<std::function<void()>> after;
    int count = 0; /* as the user is told: a renamed file is one */

    void write(const fs::path &path, std::string text)
    {
        ops.push_back({path, false, std::move(text)});
    }
    void remove(const fs::path &path)
    {
        ops.push_back({path, true, ""});
    }

    /* the records at `indexes`, each in a file named after its number (`width` digits) and name; text() is what is in it,
       sub() the folder in `folder` it goes to ("npcs/"), which its `file` then has too */
    template <class Rec, class Text, class Sub>
    void records(const fs::path &folder, std::vector<Rec> &all, const std::set<int> &indexes, int width, Text text,
                 Sub sub)
    {
        for (int index : indexes) {
            Rec &r = all[(size_t)index];
            const std::string file = r.deleted ? "" : sub(r) + content_file_name(width, r.number, r.name);

            if (!r.deleted) {
                write(folder / file, text(r));
            }
            if (!r.file.empty() && r.file != file) {
                remove(folder / r.file);
            }
            after.push_back([&r, file]() { r.file = file; });
            count++;
        }
    }

    template <class Rec, class Text>
    void records(const fs::path &folder, std::vector<Rec> &all, const std::set<int> &indexes, int width, Text text)
    {
        records(folder, all, indexes, width, text, [](const Rec &) { return std::string(); });
    }

    void recipes(const fs::path &folder, const MapData &map, Recipes was)
    {
        const TemplateNames names(map);
        const RecipeTemplates temps = names.templates();
        Recipes now = map.recipes;
        const std::vector<Recipes::Named> new_books = now.books(), old_books = was.books();

        for (size_t i = 0; i < new_books.size(); i++) {
            if (!(*new_books[i].book == *old_books[i].book)) {
                write(folder / (std::string(new_books[i].name) + ".toml"),
                      book_toml(new_books[i].name, *new_books[i].book, temps));
                count++;
            }
        }
        if (now.soulstone_equipment != was.soulstone_equipment) {
            write(folder / (std::string(SOULSTONE_FILE) + ".toml"), soulstone_toml(now.soulstone_equipment, temps));
            count++;
        }
    }

    /* a zone that went or was renamed loses its old file; the others are written */
    void zones(const fs::path &folder, const std::map<int, Zone> &now, const std::map<int, Zone> &was)
    {
        for (const auto &[id, zone] : was) {
            const auto still = now.find(id);

            if (still == now.end() || zone_file_name(still->second) != zone_file_name(zone)) {
                remove(folder / zone_file_name(zone));
                count += still == now.end();
            }
        }
        for (const auto &[id, zone] : now) {
            const auto old = was.find(id);

            if (old == was.end() || !(old->second == zone)) {
                write(folder / zone_file_name(zone), zone_toml(zone));
                count++;
            }
        }
    }
};

template <class Rec>
void name_records(std::vector<std::string> &out, const char *what, const std::vector<Rec> &all,
                  const std::set<int> &indexes)
{
    for (int i : indexes) {
        const Rec &r = all[(size_t)i];

        out.push_back(std::string(what) + (r.deleted ? " removed " : " ") + std::to_string(r.number) + ": " + r.name);
    }
}

} // namespace

std::vector<std::string> History::unsaved_files() const
{
    std::vector<std::string> out;

    for (int c = 0; c < CHUNKS * CHUNKS; c++) {
        if (unsaved.chunks[(size_t)c]) {
            out.push_back("map/" + chunk_file_name(c % CHUNKS, c / CHUNKS));
        }
    }
    name_records(out, "item", map.items, unsaved.items);
    name_records(out, "item template", map.item_templates, unsaved.templates);
    name_records(out, "NPC", map.npcs, unsaved.npcs);
    if (unsaved.areas) {
        out.push_back("areas.toml");
    }
    if (recipes_changed()) {
        out.push_back("recipes");
    }
    for (const auto &[id, zone] : map.zones) {
        const auto was = zones_saved.find(id);

        if (was == zones_saved.end() || !(was->second == zone)) {
            out.push_back("zone " + std::to_string(id) + ": " + zone.name);
        }
    }
    for (const auto &[id, zone] : zones_saved) {
        if (!map.zones.count(id)) {
            out.push_back("zone removed " + std::to_string(id) + ": " + zone.name);
        }
    }
    return out;
}

bool History::save(const std::string &dir, std::string &err, int &written)
{
    const fs::path root(dir);
    Plan plan;

    commit();
    written = 0;
    if (unsaved.areas) {
        plan.write(root / "areas.toml", areas_toml(map.areas));
        plan.after.push_back([this]() { map.areas_from_file = true; });
        plan.count++;
    }
    if (recipes_changed()) {
        plan.recipes(root / "recipes", map, recipes_saved);
    }
    if (zones_changed()) {
        plan.zones(root / "zones", map.zones, zones_saved);
    }
    for (int c = 0; c < CHUNKS * CHUNKS; c++) {
        if (!unsaved.chunks[(size_t)c]) {
            continue;
        }
        bool empty;
        const std::string text = chunk_text(map, c % CHUNKS, c / CHUNKS, empty);
        const fs::path path = root / "map" / chunk_file_name(c % CHUNKS, c / CHUNKS);

        if (empty) {
            plan.remove(path);
        } else {
            plan.write(path, text);
        }
        plan.count++;
    }
    plan.records(root / "items", map.items, unsaved.items, 6, [](const PlacedItem &it) {
        const std::string comment =
                "# item " + std::to_string(it.number) + " at " + std::to_string(it.x) + "," + std::to_string(it.y);

        return table_int(it.table, "temp") ? placed_toml(comment, placed_table(it.table, it.own))
                                           : record_toml(comment, it.table);
    });
    plan.records(root / "item_templates", map.item_templates, unsaved.templates, 4, [](const ItemTemplate &t) {
        return record_toml("# item template " + std::to_string(t.number), t.table);
    });
    plan.records(
            root, map.npcs, unsaved.npcs, 4,
            [](const Npc &n) {
                return n.kind() ? placed_toml("# NPC " + std::to_string(n.number) + " at " + std::to_string(n.x) + "," +
                                                      std::to_string(n.y),
                                              placed_npc_table(n.table, n.own))
                                : record_toml(n.comment, n.table);
            },
            [](const Npc &n) { return std::string(n.kind() ? "npcs/" : "char_templates/"); });
    if (!apply_file_ops(root, plan.ops, err)) {
        return false; /* nothing was changed on disk, and everything stays unsaved */
    }
    for (const auto &f : plan.after) {
        f();
    }
    unsaved = Unsaved();
    recipes_saved = map.recipes;
    zones_saved = map.zones;
    written = plan.count;
    return true;
}
