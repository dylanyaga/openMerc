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
 * The content files (content.h): writing the world into them and
 * loading them back.
 */
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "storage/db/record_db.h"
#include "storage/db/record_fields.h"
#include "Common/area_text.h"
#include "Common/content_read.h"
#include "Common/content_text.h"
#include "Common/recipe_text.h"
#include "Common/zone_text.h"
#include "Common/toml.h"
#include "storage/content.h"
#include "core/server.h"
#include "app/app.h"
#include "storage/storage.h"
#include "game/world/recipes.h"
#include "game/items/item_data.h"

namespace fs = std::filesystem;

namespace {

const int CHUNK = 32;
const int CHUNKS_X = MAPX / CHUNK, CHUNKS_Y = MAPY / CHUNK;
static_assert(MAPX / CHUNK == CHUNK_TILES && MAPY / CHUNK == CHUNK_TILES && CHUNK == CHUNK_TILES,
              "the shared chunk reader is 32 x 32");
const unsigned long long BUILT_FLAGS = 0xffffffffull; /* bits 0-31; 32+ are the effects' */
const char *const SUBDIRS[] = {"char_templates", "item_templates", "items", "map", "recipes", "zones"};

/* ---- records as TOML ---- */

std::string number(size_t n, int width)
{
    char buf[32];

    snprintf(buf, sizeof(buf), "%0*zu", width, n);
    return buf;
}

/* a file name part from a record's name (a C string field of `size` bytes) */
std::string slug(const char *name, size_t size)
{
    return content_slug(std::string(name, strnlen(name, size)));
}

size_t trimmed(const unsigned char *p, size_t n)
{
    while (n && p[n - 1] == 0) {
        n--;
    }
    return n;
}

/* a record as a TOML table, every field in table order (record_toml leaves the zero ones out): a string as its text
   up to the NUL */
TomlTable record_table(const unsigned char *rec, const Field *fs, size_t n)
{
    TomlTable out;

    for (size_t i = 0; i < n; i++) {
        const Field &f = fs[i];
        const unsigned char *p = rec + f.offset;
        size_t es = elem_size(f.elem), count = f.size / es;
        TomlValue v;

        switch (f.kind) {
        case Kind::num:
            v.integer = get_elem(p, f.elem);
            break;
        case Kind::arr: {
            size_t per = f.row_bytes ? f.row_bytes / es : count;

            v.type = TomlValue::Type::array;
            for (size_t r = 0; r < (per < count ? count / per : 1); r++) {
                TomlValue row;

                row.type = TomlValue::Type::array;
                for (size_t k = 0; k < (per < count ? per : count); k++) {
                    TomlValue e;

                    e.integer = get_elem(p + ((per < count ? r * per : 0) + k) * es, f.elem);
                    row.array.push_back(e);
                }
                if (per < count) {
                    v.array.push_back(row);
                } else {
                    v = row;
                }
            }
            break;
        }
        case Kind::str: {
            v.type = TomlValue::Type::string;
            v.string.assign((const char *)p, strnlen((const char *)p, f.size));
            out.emplace_back(f.column, v);
            continue;
        }
        case Kind::raw:
            v.type = TomlValue::Type::string;
            if (f.row_bytes && f.row_bytes < f.size) {
                v.type = TomlValue::Type::array;
                for (size_t r = 0; r < f.size / f.row_bytes; r++) {
                    const unsigned char *row = p + r * f.row_bytes;
                    TomlValue s;

                    s.type = TomlValue::Type::string;
                    s.string.assign((const char *)row, trimmed(row, f.row_bytes));
                    v.array.push_back(s);
                }
            } else {
                v.string.assign((const char *)p, trimmed(p, f.size));
            }
            break;
        }
        out.emplace_back(f.column, v);
    }
    return out;
}

std::string to_toml(const unsigned char *rec, const Field *fs, size_t n)
{
    return record_toml("", record_table(rec, fs, n));
}

/* <t> into <rec> (zeroed by the caller: missing keys stay 0); `shape` lists the same fields for the shared check */
bool from_toml(const TomlTable &t, unsigned char *rec, const Field *fs, const RecordField *shape, size_t n,
               std::string &err)
{
    if (!check_record(t, shape, n, err)) {
        return false;
    }
    for (const auto &kv : t) {
        const Field *f = nullptr;

        for (size_t i = 0; i < n && !f; i++) {
            if (kv.first == fs[i].column) {
                f = &fs[i];
            }
        }
        if (!f) {
            continue;
        }
        const TomlValue &v = kv.second;
        unsigned char *p = rec + f->offset;
        size_t es = elem_size(f->elem), count = f->size / es;

        switch (f->kind) {
        case Kind::num:
            put_elem(p, f->elem, v.integer);
            break;
        case Kind::arr: {
            std::vector<long long> all;

            flatten_numbers(v, all);
            for (size_t i = 0; i < count; i++) {
                put_elem(p + i * es, f->elem, all[i]);
            }
            break;
        }
        case Kind::str:
            memcpy(p, v.string.data(), v.string.size());
            break;
        case Kind::raw:
            if (f->row_bytes && f->row_bytes < f->size) {
                for (size_t r = 0; r < v.array.size(); r++) {
                    memcpy(p + r * f->row_bytes, v.array[r].string.data(), v.array[r].string.size());
                }
            } else {
                memcpy(p, v.string.data(), v.string.size());
            }
            break;
        }
    }
    return true;
}

/* ---- files ---- */

bool write_text(const fs::path &path, const std::string &text)
{
    FILE *f = fopen(path.c_str(), "w");
    bool ok;

    if (!f) {
        return false;
    }
    ok = fwrite(text.data(), 1, text.size(), f) == text.size();
    return fclose(f) == 0 && ok;
}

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

bool open_world(void)
{
    app().config.load_quiet();
    if (!storage_select() || !storage().open()) {
        fprintf(stderr, "merc-server: cannot open the world\n");
        return false;
    }
    return true;
}

/* What lies on the ground but is the world's, never content: a tombstone (it holds a dead character's
   belongings), and whatever can be taken and lies in a no-despawn place (it is where players leave things) */
bool is_loose(const struct item &x, unsigned long long tile_flags)
{
    return x.driver == IDR_TOMB || ((x.flags & IF_TAKE) && (tile_flags & MF_NOEXPIRE));
}

/* an item lying on the map, loose or not */
bool on_ground(const struct item &x)
{
    return x.used != USE_EMPTY && x.carried == 0 && (x.x || x.y);
}

bool is_placed(int in)
{
    const struct item &x = Item(in).rec();

    return on_ground(x) && !is_loose(x, Tile(XY2M(x.x, x.y))->flags);
}

/* Loose item `in` takes the number `to`: the map points to it there. */
void renumber_loose(int in, int to)
{
    const Tile at(XY2M(Item(in)->x, Item(in)->y));

    if (at->it == (unsigned int)in) {
        at->it = (unsigned int)to;
    }
    Item(to).rec() = Item(in).rec();
    Item(in).rec() = {};
}

/* Item `in` is held by a character or lies loose: give it a free number
   that no content file claims and point the holder (the map) at the new number.
   False when it is neither or no number is free. */
bool move_world_item(int in, const std::map<size_t, struct item> &claimed)
{
    int to = 0;

    for (int n = 1; n < MAXITEM; n++) {
        if (Item(n)->used == USE_EMPTY && !claimed.count((size_t)n)) {
            to = n;
            break;
        }
    }
    if (!to) {
        return false;
    }
    if (on_ground(Item(in).rec())) {
        renumber_loose(in, to);
        return true;
    }
    for (Character c : Character::all()) {
        unsigned int *slot = nullptr;

        for (unsigned int &s : c->item) {
            slot = s == (unsigned)in ? &s : slot;
        }
        for (unsigned int &s : c->worn) {
            slot = s == (unsigned)in ? &s : slot;
        }
        for (unsigned int &s : c->spell) {
            slot = s == (unsigned)in ? &s : slot;
        }
        for (unsigned int &s : c->depot) {
            slot = s == (unsigned)in ? &s : slot;
        }
        if (c.hand().holds(Item(in))) {
            c.hand().hold(Item(to));
            Item(to).rec() = Item(in).rec();
            Item(in).rec() = {};
            return true;
        }
        if (slot) {
            Item(to).rec() = Item(in).rec();
            Item(in).rec() = {};
            *slot = (unsigned)to;
            return true;
        }
    }
    return false;
}

/* ---- the crafting recipes (game/world/recipes.h) as TOML ---- */

/* an item template's name as plain text, trailing spaces dropped */
std::string plain_name(int n)
{
    const struct item &x = ItemTemplate(n).rec();
    std::string s;

    for (size_t i = 0; i < sizeof(x.name) && x.name[i]; i++) {
        unsigned char ch = (unsigned char)x.name[i];

        s += ch < 0x20 || ch >= 0x7f ? '?' : (char)ch;
    }
    while (!s.empty() && s.back() == ' ') {
        s.pop_back();
    }
    return s;
}

/* an item template's name, for a comment; with its number when another
   template has the same name (the amulet parts) */
std::string template_name(int n)
{
    if (n <= 0 || n >= MAXTITEM || ItemTemplate(n)->used == USE_EMPTY) {
        return "(no template)";
    }
    std::string s = plain_name(n);

    for (int o = 1; o < MAXTITEM; o++) {
        if (o != n && ItemTemplate(o)->used != USE_EMPTY && plain_name(o) == s) {
            return s + " (" + std::to_string(n) + ")";
        }
    }
    return s;
}

/* the item templates as the shared recipe code asks about them: the ones in the world (for the comments of what is
   written), the ones being loaded (for what is read) */
RecipeTemplates writing_templates()
{
    return {MAXTITEM, [](int n) { return n > 0 && n < MAXTITEM && ItemTemplate(n)->used != USE_EMPTY; }, template_name};
}

RecipeTemplates loaded_templates(const std::map<size_t, struct item> &temps)
{
    return {MAXTITEM, [&temps](int n) { return temps.count((size_t)n) != 0; }, nullptr};
}

} // namespace

int dump_content(const char *dir_arg, DumpCounts &n_out)
{
    fs::path dir = dir_arg ? dir_arg : "content";
    std::error_code ec;
    int counts[7] = {};

    if (!open_world()) {
        return 1;
    }
    for (const char *sub : SUBDIRS) {
        fs::create_directories(dir / sub, ec);
        for (const auto &e : fs::directory_iterator(dir / sub, ec)) {
            if (e.path().extension() == ".toml") {
                fs::remove(e.path(), ec); /* gone from the world: gone from the files */
            }
        }
    }

    bool ok = true;
    for (int n = 0; n < MAXTCHARS && ok; n++) {
        const struct character &c = game().world.char_templates[n];

        if (c.used == USE_EMPTY) {
            continue;
        }
        std::string text = "# character template " + std::to_string(n) + "\n" +
                           to_toml((const unsigned char *)&c, character_fields, character_field_count);
        ok = write_text(dir / "char_templates" / (number(n, 4) + "-" + slug(c.name, sizeof(c.name)) + ".toml"), text);
        counts[0]++;
    }
    for (int n = 0; n < MAXTITEM && ok; n++) {
        const struct item &x = game().world.item_templates[n];

        if (x.used == USE_EMPTY) {
            continue;
        }
        std::string text = "# item template " + std::to_string(n) + "\n" +
                           to_toml((const unsigned char *)&x, item_record_fields, item_content_field_count);
        ok = write_text(dir / "item_templates" / (number(n, 4) + "-" + slug(x.name, sizeof(x.name)) + ".toml"), text);
        counts[1]++;
    }
    for (int n = 1; n < MAXITEM && ok; n++) {
        const struct item &x = game().world.items[n];

        if (!is_placed(n)) {
            continue;
        }
        std::string text = "# item " + std::to_string(n) + " at " + std::to_string(x.x) + "," + std::to_string(x.y) +
                           "\n" + to_toml((const unsigned char *)&x, item_record_fields, item_content_field_count);
        ok = write_text(dir / "items" / (number(n, 6) + "-" + slug(x.name, sizeof(x.name)) + ".toml"), text);
        counts[2]++;
    }
    for (int cy = 0; cy < CHUNKS_Y && ok; cy++) {
        for (int cx = 0; cx < CHUNKS_X && ok; cx++) {
            bool empty;
            const std::string text = chunk_toml(
                    cx, cy,
                    [&](int x, int y) {
                        const struct map &m =
                                game().world.map[(size_t)(cx * CHUNK + x) + (size_t)(cy * CHUNK + y) * MAPX];

                        return ChunkTile{m.sprite, m.fsprite, m.flags & BUILT_FLAGS, m.zone};
                    },
                    empty);

            if (empty) {
                continue;
            }
            ok = write_text(dir / "map" / chunk_file_name(cx, cy), text);
            counts[3]++;
        }
    }
    for (auto &nb : game().recipes.books()) {
        ok = ok && write_text(dir / "recipes" / (std::string(nb.name) + ".toml"),
                              book_toml(nb.name, *nb.book, writing_templates()));
        counts[4]++;
    }
    ok = ok && write_text(dir / "recipes" / (std::string(SOULSTONE_FILE) + ".toml"),
                          soulstone_toml(game().recipes.soulstone_equipment, writing_templates()));
    counts[4]++;
    for (const Zone &z : game().zones.list) {
        ok = ok && write_text(dir / "zones" / zone_file_name(z), zone_toml(z));
        counts[5]++;
    }
    ok = ok && write_text(dir / "areas.toml", areas_toml(game().areas.list));
    counts[6] = (int)game().areas.list.size();
    storage().close();
    if (!ok) {
        fprintf(stderr, "merc-server: cannot write into %s\n", dir.c_str());
        return 1;
    }
    n_out = {counts[0], counts[1], counts[2], counts[3], counts[4], counts[5], counts[6]};
    return 0;
}

int load_content(const char *dir_arg, LoadCounts &n_out)
{
    fs::path dir = dir_arg ? dir_arg : "content";
    std::map<size_t, fs::path> files[4], zone_files;
    std::map<size_t, struct character> ctemps;
    std::map<size_t, struct item> itemps, placed;
    std::map<size_t, std::vector<ChunkTile>> chunks;
    std::string err, text;

    if (!fs::is_directory(dir)) {
        fprintf(stderr, "merc-server: no content directory %s (make one with merc-server dump-content)\n", dir.c_str());
        return 1;
    }
    /* read and check everything before changing anything */
    if (!list_files(dir / "char_templates", files[0], err) || !list_files(dir / "item_templates", files[1], err) ||
        !list_files(dir / "items", files[2], err) || !list_chunks(dir / "map", files[3], err) ||
        !list_files(dir / "zones", zone_files, err)) {
        fprintf(stderr, "merc-server: %s\n", err.c_str());
        return 1;
    }
    auto parse = [&](const fs::path &p, TomlTable &t) {
        if (!read_text(p, text) || !toml_parse(text, t, err)) {
            err = p.string() + ": " + (err.empty() ? "cannot read" : err);
            return false;
        }
        return true;
    };
    for (auto &kv : files[0]) {
        TomlTable t;
        struct character c = {};

        if (kv.first >= MAXTCHARS || !parse(kv.second, t) ||
            !from_toml(t, (unsigned char *)&c, character_fields, character_record, character_field_count, err) ||
            c.used == USE_EMPTY) {
            fprintf(stderr, "merc-server: %s: %s\n", kv.second.c_str(),
                    kv.first >= MAXTCHARS                ? "number out of range"
                    : c.used == USE_EMPTY && err.empty() ? "used is 0 (delete the file instead)"
                                                         : err.c_str());
            return 1;
        }
        ctemps[kv.first] = c;
    }
    for (auto &kv : files[1]) {
        TomlTable t;
        struct item x = {};

        if (kv.first >= MAXTITEM || !parse(kv.second, t) ||
            !from_toml(t, (unsigned char *)&x, item_record_fields, item_record, item_content_field_count, err) ||
            x.used == USE_EMPTY) {
            fprintf(stderr, "merc-server: %s: %s\n", kv.second.c_str(),
                    kv.first >= MAXTITEM                 ? "number out of range"
                    : x.used == USE_EMPTY && err.empty() ? "used is 0 (delete the file instead)"
                                                         : err.c_str());
            return 1;
        }
        itemps[kv.first] = x;
    }
    std::map<size_t, size_t> tile_of; /* tile -> placed item, to catch two on one tile */
    for (auto &kv : files[2]) {
        TomlTable t;
        struct item x = {};
        const char *why = nullptr;

        if (kv.first == 0 || kv.first >= MAXITEM) {
            why = "number out of range";
        } else if (!parse(kv.second, t) ||
                   !from_toml(t, (unsigned char *)&x, item_record_fields, item_record, item_content_field_count, err)) {
            why = err.c_str();
        } else if (x.used == USE_EMPTY || x.carried || (!x.x && !x.y) || x.x >= MAPX || x.y >= MAPY) {
            why = "a placed item must be in use, not carried, and on the map";
        } else if (x.driver == IDR_TOMB) {
            why = "a tombstone is not content (delete the file)";
        } else if (tile_of.count((size_t)x.x + (size_t)x.y * MAPX)) {
            why = "another placed item is on the same tile";
        }
        if (why) {
            fprintf(stderr, "merc-server: %s: %s\n", kv.second.c_str(), why);
            return 1;
        }
        tile_of[(size_t)x.x + (size_t)x.y * MAPX] = kv.first;
        placed[kv.first] = x;
    }
    for (auto &kv : files[3]) {
        TomlTable t;
        std::vector<ChunkTile> l;

        if (!parse(kv.second, t) || !chunk_from_toml(t, l, err)) {
            fprintf(stderr, "merc-server: %s: %s\n", kv.second.c_str(), err.c_str());
            return 1;
        }
        chunks[kv.first] = std::move(l);
    }
    for (auto &kv : placed) {
        const struct item &x = kv.second;
        const auto chunk = chunks.find((size_t)(x.y / CHUNK * CHUNKS_X + x.x / CHUNK));

        if (chunk != chunks.end() && is_loose(x, chunk->second[(size_t)(x.y % CHUNK * CHUNK + x.x % CHUNK)].flags)) {
            fprintf(stderr,
                    "merc-server: %s: something that can be taken in a no-despawn place is not content (delete the "
                    "file)\n",
                    files[2][kv.first].c_str());
            return 1;
        }
    }
    /* the weather zones: a file each; the number in its name is the zone's */
    Zones zones;
    for (auto &kv : zone_files) {
        TomlTable t;
        Zone z;
        bool in_range = kv.first > 0 && kv.first <= 65535;

        if (!(in_range ? parse(kv.second, t) : true) || !zone_from_toml(t, (int)kv.first, z, err)) {
            fprintf(stderr, "merc-server: %s: %s\n", kv.second.c_str(), err.c_str());
            return 1;
        }
        zones.list.push_back(std::move(z));
    }
    /* the named areas: areas.toml; a content folder without one leaves the areas as they are */
    std::vector<Area> areas;
    const bool have_areas = fs::exists(dir / "areas.toml");

    if (have_areas) {
        TomlTable t;

        if (!parse(dir / "areas.toml", t) || !areas_from_toml(t, MAPX, areas, err)) {
            fprintf(stderr, "merc-server: %s\n",
                    err.rfind(dir.string(), 0) == 0 ? err.c_str()
                                                    : (dir / "areas.toml").string().append(": " + err).c_str());
            return 1;
        }
    }
    /* the recipes: a file per book and soulstone.toml; a missing file is an
       empty book */
    Recipes recipes;
    std::error_code ec;
    for (const auto &e : fs::directory_iterator(dir / "recipes", ec)) {
        std::string stem = e.path().stem().string();
        RecipeBook *book = nullptr;
        TomlTable t;

        if (e.path().extension() != ".toml") {
            continue;
        }
        for (auto &nb : recipes.books()) {
            if (stem == nb.name) {
                book = nb.book;
            }
        }
        if (!parse(e.path(), t)) { /* err names the file */
            fprintf(stderr, "merc-server: %s\n", err.c_str());
            return 1;
        }
        err.clear();
        if (!book && stem != SOULSTONE_FILE) {
            err = "not a recipe file (potion, ring, polish, amulet, soulstone)";
        } else if (book) {
            book_from_toml(t, *book, loaded_templates(itemps), err);
        } else {
            soulstone_from_toml(t, recipes.soulstone_equipment, loaded_templates(itemps), err);
        }
        if (!err.empty()) {
            fprintf(stderr, "merc-server: %s: %s\n", e.path().c_str(), err.c_str());
            return 1;
        }
    }

    if (!open_world()) {
        return 1;
    }
    /* a content file's number may be taken by something a character carries
       (new items fill the free numbers), or by something loose: that one moves to a
       free number outside the files' */
    for (auto &kv : placed) {
        if (Item((int)kv.first)->used != USE_EMPTY && !is_placed((int)kv.first)) {
            if (!move_world_item((int)kv.first, placed)) {
                fprintf(stderr,
                        "merc-server: %s: item %zu is in use elsewhere (not carried by a character); give the file a "
                        "free number\n",
                        files[2][kv.first].c_str(), kv.first);
                storage().close();
                return 1;
            }
        }
    }

    /* templates: the files are the templates in use */
    int t_changed = 0, t_deleted = 0;
    for (int n = 0; n < MAXTCHARS; n++) {
        struct character &c = game().world.char_templates[n];
        auto it = ctemps.find((size_t)n);

        if (it != ctemps.end()) {
            t_changed += memcmp(&c, &it->second, sizeof(c)) != 0;
            c = it->second;
        } else if (c.used != USE_EMPTY) {
            c.used = USE_EMPTY;
            t_deleted++;
        }
    }
    for (int n = 0; n < MAXTITEM; n++) {
        struct item &x = game().world.item_templates[n];
        auto it = itemps.find((size_t)n);

        if (it != itemps.end()) {
            t_changed += memcmp(&x, &it->second, sizeof(x)) != 0;
            x = it->second;
        } else if (x.used != USE_EMPTY) {
            x.used = USE_EMPTY;
            t_deleted++;
        }
    }

    /* the map's built layers */
    int m_changed = 0;
    for (int k = 0; k < CHUNKS_X * CHUNKS_Y; k++) {
        int cx = k % CHUNKS_X, cy = k / CHUNKS_X;
        auto it = chunks.find((size_t)k);
        bool changed = false;

        for (int y = 0; y < CHUNK; y++) {
            for (int x = 0; x < CHUNK; x++) {
                struct map &m = game().world.map[(size_t)(cx * CHUNK + x) + (size_t)(cy * CHUNK + y) * MAPX];
                size_t t = (size_t)(y * CHUNK + x);
                unsigned short sprite = it != chunks.end() ? (unsigned short)it->second[t].sprite : 0;
                unsigned short fsprite = it != chunks.end() ? (unsigned short)it->second[t].fsprite : 0;
                unsigned short zone = it != chunks.end() ? (unsigned short)it->second[t].zone : 0;
                unsigned long long flags =
                        (m.flags & ~BUILT_FLAGS) | (it != chunks.end() ? (it->second[t].flags & BUILT_FLAGS) : 0);

                changed = changed || m.sprite != sprite || m.fsprite != fsprite || m.zone != zone || m.flags != flags;
                m.sprite = sprite;
                m.fsprite = fsprite;
                m.zone = zone;
                m.flags = flags;
            }
        }
        m_changed += changed;
    }

    /* placed items: the files are the placed items */
    int i_changed = 0, i_removed = 0;
    for (int n = 1; n < MAXITEM; n++) {
        if (is_placed(n) && !placed.count((size_t)n)) {
            struct item &x = game().world.items[n];
            size_t m = (size_t)x.x + (size_t)x.y * MAPX;

            if (game().world.map[m].it == (unsigned int)n) {
                game().world.map[m].it = 0;
            }
            x.used = USE_EMPTY;
            i_removed++;
        }
    }
    for (auto &kv : placed) {
        struct item &x = game().world.items[kv.first];
        size_t to = (size_t)kv.second.x + (size_t)kv.second.y * MAPX;

        /* the characters a spawner made are the world's state, not content (the file has none, or the ones of
           the day it was dumped): forgetting them would leave them alive and make new ones with every load */
        const bool grave = x.driver == IDR_GRAVE;
        if (x.used != USE_EMPTY && x.driver == kv.second.driver &&
            (grave || x.driver == IDR_PENTAGRAM || x.driver == IDR_SPIDERWEB || x.driver == IDR_GREENBALL)) {
            /* a grave holds the one it made last, the others three each from their second slot on */
            const int first = grave ? IDD_GRAVE_SPAWNED : 1, last = grave ? IDD_GRAVE_SPAWNED : 3;
            for (int g = first; g <= last; g++) {
                kv.second.data[g] = x.data[g];
            }
        }
        if (memcmp(&x, &kv.second, sizeof(x)) == 0) {
            continue;
        }
        if (x.used != USE_EMPTY) {
            size_t from = (size_t)x.x + (size_t)x.y * MAPX;

            if (from != to && game().world.map[from].it == (unsigned int)kv.first) {
                game().world.map[from].it = 0; /* moved */
            }
        }
        x = kv.second;
        game().world.map[to].it = (unsigned int)kv.first;
        i_changed++;
    }
    /* something loose where a content item now lies moves to a free spot beside it (a tombstone's body with it) */
    for (Item it : Item::all()) {
        if (!on_ground(it.rec())) {
            continue;
        }
        const Tile at(XY2M(it->x, it->y));
        if (at->it == (unsigned int)it.nr() || !is_loose(it.rec(), at->flags)) {
            continue;
        }
        const bool tomb = it->driver == IDR_TOMB;
        if (!it.drop_near(it->x, it->y)) { /* too late to refuse the load: it is nearly done */
            fprintf(stderr, "merc-server: warning: no free spot beside the item at %d,%d; it stays covered\n", it->x,
                    it->y);
            continue;
        }
        if (tomb) {
            Character body(TombData(it).body());
            body->x = it->x;
            body->y = it->y;
        }
    }
    /* the recipes: the files are the recipes */
    int r_changed = 0;
    {
        auto now = game().recipes.books(), from = recipes.books();

        for (size_t b = 0; b < now.size(); b++) {
            r_changed += !(*now[b].book == *from[b].book);
        }
        r_changed += game().recipes.soulstone_equipment != recipes.soulstone_equipment;
        game().recipes = std::move(recipes);
    }
    /* the zones: the files are the zones */
    int z_changed = 0;
    for (const Zone &z : zones.list) {
        const Zone *old = game().zones.find(z.id);

        z_changed += !old || !(*old == z);
    }
    for (const Zone &z : game().zones.list) {
        z_changed += !zones.find(z.id);
    }
    game().zones = std::move(zones);
    /* the areas: the file is the areas */
    int a_changed = 0;
    if (have_areas) {
        a_changed = !(game().areas.list == areas);
        game().areas.list = std::move(areas);
    }
    n_out = {t_changed, t_deleted, m_changed, i_changed, i_removed, r_changed, z_changed, a_changed};
    return 0; /* the world stays open */
}
