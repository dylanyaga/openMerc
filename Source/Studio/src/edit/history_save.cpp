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
#include "world/knowledge.h"
#include "world/quests.h"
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

    void knowledge(const fs::path &folder, const Knowledge &now, const Knowledge &was, const KnowledgeNames &names)
    {
        const auto files = knowledge_files(now, names), old_files = knowledge_files(was, names);

        for (const auto &[file, text] : files) {
            const auto old = old_files.find(file);

            if (old == old_files.end() || old->second != text) {
                write(folder / (file + ".toml"), text);
                count++;
            }
        }
        for (const auto &[file, text] : old_files) {
            if (!files.count(file)) {
                remove(folder / (file + ".toml"));
                count += !now.topic(atoi(file.c_str())); /* one that has another name now was counted */
            }
        }
    }

    /* records kept by number, compared with what the files hold: one that went or was renamed loses its old file, a new
       or changed one is written */
    template <class Rec, class Name, class Text>
    void numbered(const fs::path &folder, const std::map<int, Rec> &now, const std::map<int, Rec> &was, Name name,
                  Text text)
    {
        for (const auto &[id, rec] : was) {
            const auto still = now.find(id);

            if (still == now.end() || name(still->second) != name(rec)) {
                remove(folder / name(rec));
                count += still == now.end();
            }
        }
        for (const auto &[id, rec] : now) {
            const auto old = was.find(id);

            if (old == was.end() || !(old->second == rec)) {
                write(folder / name(rec), text(rec));
                count++;
            }
        }
    }
};

/* The records of a save as their files have them: sprites by name. One without a name is a problem: problem() has the
   first, and nothing can be saved then. */
class NamedRecords {
  public:
    explicit NamedRecords(const SpriteIds &names) : ids(names)
    {}
    template <class Rec, size_t N> TomlTable table(const char *what, const Rec &r, const RecordField (&fields)[N])
    {
        TomlTable t = r.table;
        std::string why;

        if (!sprites_to_names(t, fields, N, ids, why) && first.empty()) {
            first = std::string(what) + " " + std::to_string(r.number) + " (" + r.name + "): " + why;
        }
        return t;
    }
    const std::string &problem() const
    {
        return first;
    }

  private:
    const SpriteIds &ids;
    std::string first;
};

/* the same for the words of unsaved_files */
template <class Rec>
void name_numbered(std::vector<std::string> &out, const char *what, const std::map<int, Rec> &now,
                   const std::map<int, Rec> &was, std::string Rec::*name)
{
    for (const auto &[id, rec] : now) {
        const auto old = was.find(id);

        if (old == was.end() || !(old->second == rec)) {
            out.push_back(std::string(what) + " " + std::to_string(id) + ": " + rec.*name);
        }
    }
    for (const auto &[id, rec] : was) {
        if (!now.contains(id)) {
            out.push_back(std::string(what) + " removed " + std::to_string(id) + ": " + rec.*name);
        }
    }
}

/* what of the quests can be saved: one the server would refuse stays as it is in the files; `held` says which and why */
std::map<int, Quest> fit_quests(const MapData &map, const std::map<int, Quest> &was, std::string &held)
{
    std::map<int, Quest> out = map.quests;
    const QuestProblems wrong = quest_problems(map.quests, quest_world(map));

    held.clear();
    for (const auto &[id, why] : wrong.of) {
        const auto old = was.find(id);

        if (old != was.end() && old->second == map.quests.at(id)) {
            continue; /* nothing to write */
        }
        held += (held.empty() ? "" : "; ") + ("quest " + std::to_string(id) + ": " + why);
        if (old == was.end()) {
            out.erase(id);
        } else {
            out[id] = old->second;
        }
    }
    if (const std::string why = quest_problems(out, quest_world(map)).together; !why.empty()) {
        held += (held.empty() ? "" : "; ") + why;
        return was;
    }
    return out;
}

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
    name_records(out, "Item", map.items, unsaved.items);
    name_records(out, "Item kind", map.item_templates, unsaved.templates);
    name_records(out, "NPC", map.npcs, unsaved.npcs);
    if (unsaved.areas) {
        out.push_back("areas.toml");
    }
    if (recipes_changed()) {
        out.push_back("recipes");
    }
    name_numbered(out, "Zone", map.zones, zones_saved, &Zone::name);
    name_numbered(out, "Quest", map.quests, quests_saved, &Quest::title);
    if (knowledge_changed()) {
        const auto now = knowledge_files(map.knowledge, {}), was = knowledge_files(knowledge_saved, {});

        for (const auto &[file, text] : now) {
            const auto old = was.find(file);

            if (old == was.end() || old->second != text) {
                out.push_back("Knowledge " + file);
            }
        }
        for (const auto &[file, text] : was) {
            if (!now.count(file)) {
                out.push_back("Knowledge removed " + file);
            }
        }
    }
    return out;
}

bool History::save(const std::string &dir, const SpriteIds &ids, std::string &err, int &written)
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
        plan.numbered(root / "zones", map.zones, zones_saved, zone_file_name, zone_toml);
    }
    std::map<int, Quest> quests = quests_saved;
    std::string quests_held;

    if (quests_changed()) {
        quests = fit_quests(map, quests_saved, quests_held);
        plan.numbered(root / "quests", quests, quests_saved, quest_file_name,
                      [world = quest_world(map)](const Quest &q) { return quest_toml(q, world); });
    }
    Knowledge knowledge = knowledge_saved;
    std::string knowledge_held;

    if (knowledge_changed()) {
        knowledge = fit_knowledge(map.knowledge, knowledge_saved, knowledge_names(map), knowledge_held);
        plan.knowledge(root / "knowledge", knowledge, knowledge_saved, knowledge_names(map));
    }
    MapWriter numbers;
    const bool map_changed = dirty_chunks() > 0;

    if (map_changed && !map_numbers(map, ids, numbers, err)) {
        return false;
    }
    if (map_changed && numbers.legend() != map.legend) {
        plan.write(root / "map" / MAP_LEGEND_FILE, legend_toml(numbers.legend()));
        plan.after.push_back([this, &numbers]() { map.legend = numbers.legend(); });
    }
    for (int c = 0; c < CHUNKS * CHUNKS; c++) {
        if (!unsaved.chunks[(size_t)c]) {
            continue;
        }
        bool empty;
        const std::string text = chunk_text(map, numbers, c % CHUNKS, c / CHUNKS, empty);
        const fs::path path = root / "map" / chunk_file_name(c % CHUNKS, c / CHUNKS);

        if (empty) {
            plan.remove(path);
        } else {
            plan.write(path, text);
        }
        plan.count++;
    }
    NamedRecords named(ids);

    plan.records(root / "items", map.items, unsaved.items, 6, [&named](const PlacedItem &it) {
        const std::string comment =
                "# item " + std::to_string(it.number) + " at " + std::to_string(it.x) + "," + std::to_string(it.y);

        const TomlTable table = named.table("Item", it, item_record);

        return table_int(table, "temp") ? placed_toml(comment, placed_table(table, it.own))
                                        : record_toml(comment, table);
    });
    plan.records(root / "item_templates", map.item_templates, unsaved.templates, 4, [&named](const ItemTemplate &t) {
        return record_toml("# item template " + std::to_string(t.number), named.table("Item kind", t, item_record));
    });
    plan.records(
            root, map.npcs, unsaved.npcs, 4,
            [&named](const Npc &n) {
                const TomlTable table = named.table("NPC", n, character_record);

                return n.kind() ? placed_toml("# NPC " + std::to_string(n.number) + " at " + std::to_string(n.x) + "," +
                                                      std::to_string(n.y),
                                              placed_npc_table(table, n.own))
                                : record_toml(n.comment, table);
            },
            [](const Npc &n) { return std::string(n.kind() ? "npcs/" : "char_templates/"); });
    if (!named.problem().empty()) {
        err = named.problem();
        return false;
    }
    if (!apply_file_ops(root, plan.ops, err)) {
        return false; /* nothing was changed on disk, and everything stays unsaved */
    }
    for (const auto &f : plan.after) {
        f();
    }
    unsaved = Unsaved();
    recipes_saved = map.recipes;
    zones_saved = map.zones;
    quests_saved = std::move(quests);
    knowledge_saved = std::move(knowledge);
    held = quests_held + (quests_held.empty() || knowledge_held.empty() ? "" : "; ") + knowledge_held;
    written = plan.count;
    return true;
}
