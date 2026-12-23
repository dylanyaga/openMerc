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
#include <functional>

#include "Common/placed_item.h"
#include "Common/area_text.h"
#include "Common/content_text.h"
#include "Common/recipe_text.h"
#include "Common/toml.h"
#include "Common/zone_text.h"
#include "core/server.h"
#include "storage/content_files.h"
#include "storage/db/record_fields.h"
#include "storage/record_toml.h"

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

        if (e.path().extension() != ".toml") {
            continue;
        }
        if (!parse_chunk_name(e.path().filename().string(), cx, cy)) {
            err = e.path().string() + ": not a map chunk name (CC-RR.toml, 00..31)";
            return false;
        }
        out[(size_t)(cy * CHUNKS_X + cx)] = e.path();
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
                  const std::function<std::string(size_t nr, const Record &)> &check, std::map<size_t, Record> &out,
                  std::map<size_t, fs::path> &files, std::string &err, const Completes &complete = nullptr)
{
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
        if ((complete && !complete(nr, t, why)) ||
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

bool ContentFiles::read(const fs::path &dir, std::string &err)
{
    return read_templates(dir, err) && read_items(dir / "items", err) && read_map(dir / "map", err) &&
           check_loose(err) && read_recipes(dir / "recipes", err) && read_zones(dir / "zones", err) &&
           read_areas(dir / "areas.toml", err);
}

bool ContentFiles::read_templates(const fs::path &dir, std::string &err)
{
    std::map<size_t, fs::path> files;

    return read_records<struct character>(dir / "char_templates", MAXTCHARS, character_fields, character_record,
                                          character_field_count, in_use<struct character>, char_templates, files,
                                          err) &&
           read_records<struct item>(dir / "item_templates", MAXTITEM, item_record_fields, item_record,
                                     item_content_field_count, in_use<struct item>, item_templates, files, err);
}

bool ContentFiles::read_items(const fs::path &dir, std::string &err)
{
    std::map<size_t, size_t> tile_of;  /* tile -> placed item, to catch two on one tile */
    std::map<size_t, uint32_t> own;    /* which values each has of its own */
    std::map<int64_t, TomlTable> made; /* the kinds as tables: thousands of items share a few hundred */

    const auto of_its_kind = [&](size_t nr, TomlTable &t, std::string &why) {
        const int64_t kind = placed_kind(t);

        if (!kind) {
            return true; /* a thing without a kind: the file is the whole record */
        }
        const auto k = item_templates.find((size_t)kind);

        if (kind < 0 || k == item_templates.end()) {
            why = "temp: there is no item template " + std::to_string(kind);
            return false;
        }
        TomlTable &table = made[kind];

        if (table.empty()) {
            table = record_table((const unsigned char *)&k->second, item_record_fields, item_content_field_count);
        }
        TomlTable whole;
        const bool ok = resolve_placed(t, table, whole, own[nr], why);

        t = std::move(whole);
        return ok;
    };
    const bool ok = read_records<struct item>(
            dir, MAXITEM, item_record_fields, item_record, item_content_field_count,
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
                return "";
            },
            items, item_files, err, of_its_kind);

    for (const auto &[nr, bits] : own) {
        if (const auto it = items.find(nr); it != items.end()) {
            it->second.own = bits;
        }
    }
    return ok;
}

bool ContentFiles::read_map(const fs::path &dir, std::string &err)
{
    std::map<size_t, fs::path> files;

    if (!list_chunks(dir, files, err)) {
        return false;
    }
    for (const auto &[nr, path] : files) {
        TomlTable t;
        std::string why;

        if (!parse(path, t, err)) {
            return false;
        }
        if (!chunk_from_toml(t, chunks[nr], why)) {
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
