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
 * Reading the content files (content_files.h).
 */
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <algorithm>
#include <functional>

#include "Common/placed_item.h"
#include "Common/placed_npc.h"
#include "Common/knowledge_text.h"
#include "Common/quest_text.h"
#include "Common/area_text.h"
#include "Common/content_text.h"
#include "Common/recipe_text.h"
#include "Common/toml.h"
#include "Common/zone_text.h"
#include "core/server.h"
#include "storage/content_files.h"
#include "storage/db/record_fields.h"
#include "storage/record_toml.h"
#include "app/app.h"
#include "app/game.h"

namespace fs = std::filesystem;

static_assert(MAPX / CHUNK == CHUNK_TILES && MAPY / CHUNK == CHUNK_TILES, "the shared chunk reader is 32 x 32");

namespace {

bool read_text(const fs::path &path, std::string &out)
{
    FILE *f = fopen(path.c_str(), "r");
    char buf[65536];
    size_t n;

    if (!f) {
        return false;
    }
    out.clear();
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0) {
        out.append(buf, n);
    }
    fclose(f);
    return true;
}

/* the content files of a directory: number -> path (from "NNNN-name.toml") */
bool list_files(const fs::path &dir, std::map<size_t, fs::path> &out, std::string &err)
{
    std::error_code ec;

    out.clear();
    if (!fs::is_directory(dir, ec)) {
        return true;
    }
    for (const auto &e : fs::directory_iterator(dir, ec)) {
        std::string name = e.path().filename().string();

        if (e.path().extension() != ".toml" || name.empty() || !isdigit((unsigned char)name[0])) {
            continue;
        }
        size_t nr = (size_t)strtoull(name.c_str(), nullptr, 10);

        if (out.count(nr)) {
            err = e.path().string() + ": number " + std::to_string(nr) + " also in " + out[nr].string();
            return false;
        }
        out[nr] = e.path();
    }
    return true;
}

/* the map files: "CC-RR.toml" -> chunk number */
bool list_chunks(const fs::path &dir, std::map<size_t, fs::path> &out, std::string &err)
{
    std::error_code ec;

    out.clear();
    if (!fs::is_directory(dir, ec)) {
        return true;
    }
    for (const auto &e : fs::directory_iterator(dir, ec)) {
        int cx, cy;

        if (e.path().extension() != ".toml" || e.path().filename() == MAP_LEGEND_FILE) {
            continue;
        }
        if (!parse_chunk_name(e.path().filename().string(), cx, cy)) {
            err = e.path().string() + ": not a map chunk name (CC-RR.toml, 00..31)";
            return false;
        }
        fs::path &path = out[(size_t)(cy * CHUNKS_X + cx)];

        if (!path.empty()) {
            err = e.path().string() + ": the same part of the map as " + path.string();
            return false;
        }
        path = e.path();
    }
    return true;
}

/* the file as a table */
bool parse(const fs::path &p, TomlTable &t, std::string &err)
{
    std::string text;

    if (!read_text(p, text)) {
        err = p.string() + ": cannot read";
        return false;
    }
    if (!toml_parse(text, t, err)) {
        err = p.string() + ": " + err;
        return false;
    }
    return true;
}

bool fail(const fs::path &p, const std::string &why, std::string &err)
{
    err = p.string() + ": " + why;
    return false;
}

/* what makes the whole record of a file's table, in place; false with the reason */
using Completes = std::function<bool(size_t nr, TomlTable &t, std::string &why)>;

/* every numbered file of a folder as a record of one kind; check() has the last word (empty: fine). A file that does not
   hold the whole record is completed first. */
template <class Record>
bool read_records(const fs::path &dir, size_t max, const Field *fields, const RecordField *shape, size_t count,
                  const SpriteTable &sprites, const std::function<std::string(size_t nr, const Record &)> &check,
                  std::map<size_t, Record> &out, std::map<size_t, fs::path> &files, std::string &err,
                  const Completes &complete = nullptr)
{
    const SpriteIds ids = sprites.ids();

    if (!list_files(dir, files, err)) {
        return false;
    }
    for (const auto &[nr, path] : files) {
        TomlTable t;
        Record r = {};
        std::string why;

        if (nr >= max) {
            return fail(path, "number out of range", err);
        }
        if (!parse(path, t, err)) {
            return false;
        }
        if (!sprites_to_numbers(t, shape, count, ids, why) || (complete && !complete(nr, t, why)) ||
            !record_from_toml(t, (unsigned char *)&r, fields, shape, count, why) || !(why = check(nr, r)).empty()) {
            return fail(path, why, err);
        }
        out[nr] = r;
    }
    return true;
}

template <class Record> std::string in_use(size_t, const Record &r)
{
    return r.used == USE_EMPTY ? "used is 0 (delete the file instead)" : "";
}

/* whether somebody can look like that; 0: it says nothing */
bool is_look(const SpriteTable &sprites, int number)
{
    return !number || sprites.name(number).starts_with("characters/");
}

/* what is wrong with how it looks, or with the look it gives its wearer; empty: nothing */
std::string wrong_look(const SpriteTable &sprites, const struct character &c)
{
    return is_look(sprites, c.sprite) ? "" : "sprite: " + sprites.name(c.sprite) + " is not a character";
}
std::string wrong_look(const SpriteTable &sprites, const struct item &x)
{
    return is_look(sprites, x.sprite_override)
                   ? ""
                   : "sprite_override: " + sprites.name(x.sprite_override) + " is not a character";
}

using Resolves = bool (*)(const TomlTable &file, const TomlTable &kind, TomlTable &record, uint32_t &own,
                          std::string &err);

/* Completes the files of placed things (Common/placed.h) from the records of their kinds, and keeps which values each has
   of its own. */
template <class Record> class FromKinds {
  public:
    FromKinds(const std::map<size_t, Record> &kinds, const char *what, const Field *fields, size_t count,
              Resolves resolves)
        : kinds_(kinds), what_(what), fields_(fields), count_(count), resolves_(resolves)
    {}

    bool complete(size_t nr, TomlTable &t, std::string &why)
    {
        const int64_t kind = placed_kind(t);
        const auto k = kinds_.find((size_t)kind);

        if (kind < 0 || k == kinds_.end()) {
            why = std::string("temp: there is no ") + what_ + " " + std::to_string(kind);
            return false;
        }
        TomlTable &table = made_[kind];

        if (table.empty()) {
            table = record_table((const unsigned char *)&k->second, fields_, count_);
        }
        TomlTable whole;
        const bool ok = resolves_(t, table, whole, own_[nr], why);

        t = std::move(whole);
        return ok;
    }

    void put_own(std::map<size_t, Record> &placed) const
    {
        for (const auto &[nr, bits] : own_) {
            if (const auto it = placed.find(nr); it != placed.end()) {
                it->second.own = bits;
            }
        }
    }

  private:
    const std::map<size_t, Record> &kinds_;
    const char *what_;
    const Field *fields_;
    size_t count_;
    Resolves resolves_;
    std::map<size_t, uint32_t> own_;
    std::map<int64_t, TomlTable> made_; /* the kinds as tables: thousands of things share a few hundred */
};

/* the item templates being loaded, as the shared recipe code asks about them */
RecipeTemplates loaded_templates(const std::map<size_t, struct item> &temps)
{
    return {MAXTITEM, [&temps](int n) { return temps.count((size_t)n) != 0; }, nullptr};
}

} // namespace

/* What lies on the ground but is the world's, never content: a tombstone (it holds a dead character's
   belongings), and whatever can be taken and lies in a no-despawn place (it is where players leave things) */
bool is_loose(const struct item &x, unsigned long long tile_flags)
{
    return x.driver == IDR_TOMB || ((x.flags & IF_TAKE) && (tile_flags & MF_NOEXPIRE));
}

bool read_map_legend(const fs::path &dir, MapLegend &legend, std::string &err)
{
    const fs::path file = dir / MAP_LEGEND_FILE;
    TomlTable t;
    std::string why;

    legend.clear();
    if (!fs::exists(file)) {
        return true;
    }
    return parse(file, t, err) && (legend_from_toml(t, legend, why) || fail(file, why, err));
}

fs::path sprites_folder(const fs::path &content)
{
    const std::string named = app().config.get("sprites", "");
    const fs::path above = fs::absolute(content).lexically_normal() / "..";

    if (!named.empty()) {
        return named;
    }
    for (const fs::path &there : {above / "sprites", above / "../../Resources/Sprites"}) {
        if (fs::is_directory(there)) {
            return there.lexically_normal();
        }
    }
    return {};
}

bool ContentFiles::read(const fs::path &dir, std::string &err)
{
    return read_sprites(dir, err) && read_templates(dir, err) && read_npcs(dir / "npcs", err) &&
           read_items(dir / "items", err) && read_map(dir / "map", err) && check_loose(err) &&
           read_recipes(dir / "recipes", err) && read_zones(dir / "zones", err) &&
           read_areas(dir / "areas.toml", err) && read_quests(dir / "quests", err) &&
           read_knowledge(dir / "knowledge", err) && read_tables(dir / "tables", err);
}

bool ContentFiles::read_sprites(const fs::path &dir, std::string &err)
{
    const fs::path folder = sprites_folder(dir);
    std::vector<std::string> names;
    SpriteBook pictures;

    if (folder.empty() && known_sprites().names().empty()) {
        return fail(dir, "there is no folder of sprites beside it (server.conf can name one: sprites)", err);
    }
    if (folder.empty()) {
        return true;
    }
    if (!pictures.load(folder.string(), err)) {
        return false;
    }
    for (const SpritePicture &p : pictures.pictures()) {
        names.push_back(p.name);
    }
    sprites = game().sprites; /* those the world knows keep their numbers */
    if (!sprites->take(names)) {
        return fail(folder, "there are more pictures than the " + std::to_string(SPRITE_ID_MAX) + " a world can number",
                    err);
    }
    return true;
}

bool ContentFiles::read_templates(const fs::path &dir, std::string &err)
{
    const SpriteTable &known = known_sprites();
    std::map<size_t, fs::path> files;
    const auto a_kind = [&known]<class Record>(size_t nr, const Record &r) {
        const std::string look = wrong_look(known, r);

        return look.empty() ? in_use(nr, r) : look;
    };
    const auto of_characters = [&a_kind](size_t nr, const struct character &c) {
        return c.temp ? "temp: only a placed NPC (npcs/) has a kind" : a_kind(nr, c);
    };

    return read_records<struct character>(dir / "char_templates", MAXTCHARS, character_fields, character_record,
                                          character_content_field_count, known, of_characters, char_templates, files,
                                          err) &&
           read_records<struct item>(dir / "item_templates", MAXTITEM, item_record_fields, item_record,
                                     item_content_field_count, known, a_kind, item_templates, files, err);
}

/* the placed NPCs, made whole: the game knows them as templates that respawn, under their own numbers */
bool ContentFiles::read_npcs(const fs::path &dir, std::string &err)
{
    FromKinds<struct character> kinds(char_templates, "character template", character_fields,
                                      character_content_field_count, resolve_placed_npc);
    std::map<size_t, struct character> npcs;
    std::map<size_t, fs::path> files;
    const auto check = [this](size_t nr, const struct character &c) -> std::string {
        if (char_templates.count(nr)) {
            return "number " + std::to_string(nr) + " is also a character template's";
        }
        if (c.x < 1 || c.x >= MAPX || c.y < 1 || c.y >= MAPY) {
            return "a placed NPC must stand on the map";
        }
        const std::string look = wrong_look(known_sprites(), c);

        return look.empty() ? in_use(nr, c) : look;
    };

    if (!read_records<struct character>(
                dir, MAXTCHARS, character_fields, character_record, character_content_field_count, known_sprites(),
                check, npcs, files, err,
                [&](size_t nr, TomlTable &t, std::string &why) { return kinds.complete(nr, t, why); })) {
        return false;
    }
    kinds.put_own(npcs);
    char_templates.merge(npcs);
    return true;
}

bool ContentFiles::read_items(const fs::path &dir, std::string &err)
{
    std::map<size_t, size_t> tile_of; /* tile -> placed item, to catch two on one tile */
    FromKinds<struct item> kinds(item_templates, "item template", item_record_fields, item_content_field_count,
                                 resolve_placed);
    const auto of_its_kind = [&kinds](size_t nr, TomlTable &t, std::string &why) {
        return !placed_kind(t) || kinds.complete(nr, t, why); /* without a kind the file is the whole record */
    };
    const bool ok = read_records<struct item>(
            dir, MAXITEM, item_record_fields, item_record, item_content_field_count, known_sprites(),
            [&](size_t nr, const struct item &x) -> std::string {
                if (nr == 0) {
                    return "number out of range";
                }
                if (x.used == USE_EMPTY || x.carried || (!x.x && !x.y) || x.x >= MAPX || x.y >= MAPY) {
                    return "a placed item must be in use, not carried, and on the map";
                }
                if (x.driver == IDR_TOMB) {
                    return "a tombstone is not content (delete the file)";
                }
                if (!tile_of.emplace((size_t)XY2M(x.x, x.y), nr).second) {
                    return "another placed item is on the same tile";
                }
                return wrong_look(known_sprites(), x);
            },
            items, item_files, err, of_its_kind);

    kinds.put_own(items);
    return ok;
}

bool ContentFiles::read_map(const fs::path &dir, std::string &err)
{
    std::map<size_t, fs::path> files;
    MapLegend legend;
    MapReader numbers;
    std::string wrong;

    if (!list_chunks(dir, files, err) || !read_map_legend(dir, legend, err)) {
        return false;
    }
    if (!numbers.use(legend, known_sprites().ids(), wrong)) {
        return fail(dir / MAP_LEGEND_FILE, wrong, err);
    }
    for (const auto &[nr, path] : files) {
        TomlTable t;
        std::string why;

        if (!parse(path, t, err)) {
            return false;
        }
        if (!chunk_from_toml(t, chunks[nr], why) || !numbers.translate(chunks[nr], why)) {
            return fail(path, why, err);
        }
    }
    return true;
}

bool ContentFiles::check_loose(std::string &err) const
{
    for (const auto &[nr, x] : items) {
        const auto chunk = chunks.find((size_t)(x.y / CHUNK * CHUNKS_X + x.x / CHUNK));

        if (chunk != chunks.end() && is_loose(x, chunk->second[(size_t)(x.y % CHUNK * CHUNK + x.x % CHUNK)].flags)) {
            return fail(item_files.at(nr),
                        "something that can be taken in a no-despawn place is not content (delete the file)", err);
        }
    }
    return true;
}

/* a file per book and soulstone.toml; a missing file is an empty book */
bool ContentFiles::read_recipes(const fs::path &dir, std::string &err)
{
    std::error_code ec;

    for (const auto &e : fs::directory_iterator(dir, ec)) {
        const std::string stem = e.path().stem().string();
        RecipeBook *book = nullptr;
        std::string why;
        TomlTable t;

        if (e.path().extension() != ".toml") {
            continue;
        }
        for (auto &nb : recipes.books()) {
            if (stem == nb.name) {
                book = nb.book;
            }
        }
        if (!book && stem != SOULSTONE_FILE) {
            return fail(e.path(), "not a recipe file (potion, ring, polish, amulet, soulstone)", err);
        }
        if (!parse(e.path(), t, err)) {
            return false;
        }
        if (book) {
            book_from_toml(t, *book, loaded_templates(item_templates), why);
        } else {
            soulstone_from_toml(t, recipes.soulstone_equipment, loaded_templates(item_templates), why);
        }
        if (!why.empty()) {
            return fail(e.path(), why, err);
        }
    }
    return true;
}

/* a file each; the number in its name is the zone's */
bool ContentFiles::read_zones(const fs::path &dir, std::string &err)
{
    std::map<size_t, fs::path> files;

    if (!list_files(dir, files, err)) {
        return false;
    }
    for (const auto &[nr, path] : files) {
        TomlTable t;
        std::string why;
        Zone z;

        if (nr > 0 && nr <= 65535 && !parse(path, t, err)) {
            return false;
        }
        if (!zone_from_toml(t, (int)nr, z, why)) { /* and says so when the number is out of range */
            return fail(path, why, err);
        }
        zones.list.push_back(std::move(z));
    }
    return true;
}

bool ContentFiles::read_areas(const fs::path &file, std::string &err)
{
    TomlTable t;
    std::string why;

    if (!fs::exists(file)) {
        return true;
    }
    areas.emplace();
    if (!parse(file, t, err)) {
        return false;
    }
    return areas_from_toml(t, MAPX, *areas, why) || fail(file, why, err);
}

bool ContentFiles::read_quests(const fs::path &dir, std::string &err)
{
    const std::vector<Area> &places = areas ? *areas : game().areas.list;
    const auto placed = [this](int n) {
        const auto at = char_templates.find((size_t)n);

        return at != char_templates.end() && at->second.temp != 0; /* it has a kind: it is none */
    };
    const auto is_quests = [&](int n, bool wanted) {
        const auto at = item_templates.find((size_t)n);

        return at != item_templates.end() && at->second.used && (at->second.driver == IDR_QUESTITEM) == wanted;
    };
    const QuestWorld world = {.npc = placed,
                              .kind = [&](int n) { return char_templates.count((size_t)n) && !placed(n); },
                              .item = [&](int n) { return is_quests(n, false); },
                              .quest_item = [&](int n) { return is_quests(n, true); },
                              .placed_item =
                                      [&](int n) {
                                          const auto at = items.find((size_t)n);

                                          return at != items.end() && (at->second.flags & IF_USE);
                                      },
                              .area =
                                      [&places](const std::string &name) {
                                          return std::any_of(places.begin(), places.end(),
                                                             [&name](const Area &a) { return a.name == name; });
                                      },
                              .character_name = nullptr,
                              .item_name = nullptr};
    std::map<size_t, fs::path> files;
    std::vector<Quest> list;
    std::string why;

    if (!list_files(dir, files, err)) {
        return false;
    }
    for (const auto &[nr, path] : files) {
        TomlTable t;

        list.emplace_back();
        if (!parse(path, t, err)) {
            return false;
        }
        if (!quest_from_toml(t, (int)nr, world, list.back(), why)) {
            return fail(path, why, err);
        }
    }
    if (!check_quest_links(list, why)) {
        return fail(dir, why, err);
    }
    quests = QuestBook(std::move(list));
    return true;
}

/* the folder's files, each taken by read(name, toml, why) */
template <class Read> static bool read_each(const fs::path &dir, std::string &err, Read read)
{
    std::error_code ec;

    for (const auto &e : fs::directory_iterator(dir, ec)) {
        TomlTable t;
        std::string why;

        if (e.path().extension() != ".toml") {
            continue;
        }
        if (!parse(e.path(), t, err)) {
            return false;
        }
        if (!read(e.path().stem().string(), t, why)) {
            return fail(e.path(), why, err);
        }
    }
    return true;
}

bool ContentFiles::read_knowledge(const fs::path &dir, std::string &err)
{
    const KnowledgeNames names = {.npc = [this](int n) { return char_templates.count((size_t)n) != 0; },
                                  .npc_name = nullptr};
    std::string why;

    return read_each(dir, err,
                     [&](const std::string &name, const TomlTable &t, std::string &wrong) {
                         return read_knowledge_file(name, t, names, knowledge, wrong);
                     }) &&
           (finish_knowledge(knowledge, why) || fail(dir, why, err));
}

const SpriteTable &ContentFiles::known_sprites() const
{
    return sprites ? *sprites : game().sprites;
}

bool ContentFiles::read_tables(const fs::path &dir, std::string &err)
{
    const TableNames names = {.item = [this](int n) { return item_templates.count((size_t)n) != 0; },
                              .npc = [this](int n) { return char_templates.count((size_t)n) != 0; },
                              .item_name = nullptr,
                              .npc_name = nullptr,
                              .sprite = [this](const std::string &s) { return known_sprites().number(s) != 0; }};

    return read_each(dir, err, [&](const std::string &name, const TomlTable &t, std::string &wrong) {
        return read_table_file(name, t, names, tables, wrong);
    });
}
