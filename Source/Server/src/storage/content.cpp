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
#include "storage/toml.h"
#include "storage/content.h"
#include "core/server.h"
#include "app/app.h"
#include "storage/storage.h"
#include "game/world/recipes.h"

namespace fs = std::filesystem;

namespace {

const int CHUNK = 32;
const int CHUNKS_X = MAPX / CHUNK, CHUNKS_Y = MAPY / CHUNK;
const unsigned long long BUILT_FLAGS = 0xffffffffull; /* bits 0-31; 32+ are the effects' */
const char *const SUBDIRS[] = {"char_templates", "item_templates", "items", "map", "recipes", "zones"};

/* ---- records as TOML ---- */

std::string number(size_t n, int width)
{
    char buf[32];

    snprintf(buf, sizeof(buf), "%0*zu", width, n);
    return buf;
}

/* a file name part from a record's name: lower case, letters and digits */
std::string slug(const char *name, size_t size)
{
    std::string out;

    for (size_t i = 0; i < size && name[i] && out.size() < 30; i++) {
        unsigned char c = (unsigned char)name[i];

        if (isalnum(c) && c < 0x80) {
            out += (char)tolower(c);
        } else if (!out.empty() && out.back() != '-') {
            out += '-';
        }
    }
    while (!out.empty() && out.back() == '-') {
        out.pop_back();
    }
    return out.empty() ? "unnamed" : out;
}

size_t trimmed(const unsigned char *p, size_t n)
{
    while (n && p[n - 1] == 0) {
        n--;
    }
    return n;
}

std::string numbers(const unsigned char *p, Elem e, size_t from, size_t count)
{
    std::string out = "[";
    size_t es = elem_size(e);

    for (size_t i = 0; i < count; i++) {
        out += (i ? ", " : "") + std::to_string(get_elem(p + (from + i) * es, e));
    }
    return out + "]";
}

bool zero(const unsigned char *p, size_t n)
{
    return trimmed(p, n) == 0;
}

/* the fields that aren't zero (a missing key loads as zero; `used` always);
   a string as its text up to the NUL plus, if there are leftover bytes
   after it, <column>_tail with the rest */
std::string to_toml(const unsigned char *rec, const Field *fs, size_t n)
{
    std::string out;
    char key[48];

    for (size_t i = 0; i < n; i++) {
        const Field &f = fs[i];
        const unsigned char *p = rec + f.offset;
        size_t es = elem_size(f.elem), count = f.size / es;

        if (zero(p, f.size) && strcmp(f.column, "used")) {
            continue;
        }
        snprintf(key, sizeof(key), "%-19s = ", f.column);
        out += key;
        switch (f.kind) {
        case Kind::num:
            out += std::to_string(get_elem(p, f.elem));
            break;
        case Kind::arr: {
            size_t per = f.row_bytes ? f.row_bytes / es : count;

            if (per < count) {
                out += "[\n";
                for (size_t r = 0; r < count / per; r++) {
                    out += "  " + numbers(p, f.elem, r * per, per) + ",\n";
                }
                out += "]";
            } else {
                out += numbers(p, f.elem, 0, count);
            }
            break;
        }
        case Kind::str: {
            size_t len = strnlen((const char *)p, f.size), all = trimmed(p, f.size);

            out += toml_quote(p, len);
            if (all > len + 1) {
                snprintf(key, sizeof(key), "\n%-19s = ", (std::string(f.column) + "_tail").c_str());
                out += key + toml_quote(p + len + 1, all - len - 1);
            }
            break;
        }
        case Kind::raw:
            if (f.row_bytes && f.row_bytes < f.size) {
                out += "[\n";
                for (size_t r = 0; r < f.size / f.row_bytes; r++) {
                    const unsigned char *row = p + r * f.row_bytes;

                    out += "  " + toml_quote(row, trimmed(row, f.row_bytes)) + ",\n";
                }
                out += "]";
            } else {
                out += toml_quote(p, trimmed(p, f.size));
            }
            break;
        }
        out += "\n";
    }
    return out;
}

void flatten(const TomlValue &v, std::vector<int64_t> &out, bool &ok)
{
    if (v.type == TomlValue::Type::array) {
        for (const TomlValue &e : v.array) {
            flatten(e, out, ok);
        }
    } else if (v.type == TomlValue::Type::integer) {
        out.push_back(v.integer);
    } else {
        ok = false;
    }
}

/* <t> into <rec> (zeroed by the caller: missing keys stay 0) */
bool from_toml(const TomlTable &t, unsigned char *rec, const Field *fs, size_t n, std::string &err)
{
    for (const auto &kv : t) {
        const Field *f = nullptr;
        bool tail = false;

        for (size_t i = 0; i < n && !f; i++) {
            if (kv.first == fs[i].column) {
                f = &fs[i];
            } else if (fs[i].kind == Kind::str && kv.first == std::string(fs[i].column) + "_tail") {
                f = &fs[i];
                tail = true;
            }
        }
        if (!f) {
            err = "unknown key " + kv.first;
            return false;
        }
        if (tail) {
            continue; /* after the string itself, below */
        }
        const TomlValue &v = kv.second;
        unsigned char *p = rec + f->offset;
        size_t es = elem_size(f->elem), count = f->size / es;

        switch (f->kind) {
        case Kind::num:
            if (v.type != TomlValue::Type::integer) {
                err = kv.first + ": expected a number";
                return false;
            }
            put_elem(p, f->elem, v.integer);
            break;
        case Kind::arr: {
            std::vector<int64_t> all;
            bool ok = v.type == TomlValue::Type::array;

            flatten(v, all, ok);
            if (!ok || all.size() != count) {
                err = kv.first + ": expected " + std::to_string(count) + " numbers";
                return false;
            }
            for (size_t i = 0; i < count; i++) {
                put_elem(p + i * es, f->elem, all[i]);
            }
            break;
        }
        case Kind::str:
            if (v.type != TomlValue::Type::string || v.string.size() > f->size) {
                err = kv.first + ": expected a string of at most " + std::to_string(f->size) + " bytes";
                return false;
            }
            memcpy(p, v.string.data(), v.string.size());
            if (const TomlValue *tv = toml_find(t, kv.first + "_tail")) {
                size_t at = v.string.size() + 1;

                if (tv->type != TomlValue::Type::string || at + tv->string.size() > f->size) {
                    err = kv.first + "_tail: expected a string that fits after " + kv.first;
                    return false;
                }
                memcpy(p + at, tv->string.data(), tv->string.size());
            }
            break;
        case Kind::raw:
            if (f->row_bytes && f->row_bytes < f->size) {
                size_t rows = f->size / f->row_bytes;

                if (v.type != TomlValue::Type::array || v.array.size() > rows) {
                    err = kv.first + ": expected at most " + std::to_string(rows) + " strings";
                    return false;
                }
                for (size_t r = 0; r < v.array.size(); r++) {
                    const TomlValue &row = v.array[r];

                    if (row.type != TomlValue::Type::string || row.string.size() > f->row_bytes) {
                        err = kv.first + ": row " + std::to_string(r) + ": expected a string of at most " +
                              std::to_string(f->row_bytes) + " bytes";
                        return false;
                    }
                    memcpy(p + r * f->row_bytes, row.string.data(), row.string.size());
                }
            } else {
                if (v.type != TomlValue::Type::string || v.string.size() > f->size) {
                    err = kv.first + ": expected a string of at most " + std::to_string(f->size) + " bytes";
                    return false;
                }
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
        char rest;

        if (e.path().extension() != ".toml") {
            continue;
        }
        if (sscanf(e.path().filename().c_str(), "%d-%d.tom%c", &cx, &cy, &rest) != 3 || cx < 0 || cy < 0 ||
            cx >= CHUNKS_X || cy >= CHUNKS_Y) {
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

bool is_placed(int in)
{
    const struct item &x = game().world.items[in];

    return x.used != USE_EMPTY && x.carried == 0 && (x.x || x.y);
}

/* Item `in` is held by a character: give it a free number that no content file
   claims and point the holder at the new number. False when it has no holder or
   no number is free. */
bool move_carried_item(int in, const std::map<size_t, struct item> &claimed)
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

/* A season's weather in a zone file: a list of [weight, hours from, hours to, ["kind", from, to]...]. The text
   of what is wrong, or nullptr. */
const char *parse_climate(const TomlValue &list, std::vector<WeatherSpell> &out)
{
    auto whole = [](const TomlValue &v, int64_t lo, int64_t hi) {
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

struct Layers {
    std::vector<int64_t> sprite, fsprite, flags, zone;
};

/* the zone layer is left out of a chunk without zones, and may be left out of any file */
const char *const LAYER_NAMES[] = {"sprite", "fsprite", "flags", "zone"};
const int LAYERS = 4;

/* ---- the crafting recipes (game/world/recipes.h) as TOML ---- */

const char *const SOULSTONE_FILE = "soulstone";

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

std::string book_to_toml(const char *name, const RecipeBook &b)
{
    std::string t = std::string("# recipes: ") + name +
                    "; rows [base, ingredient, result] or, refused, [base, ingredient, \"what the user is told\"]\n"
                    "# (item template numbers; ingredient 0 = nothing in the hand; miss = told when no row fits)\n";
    std::string mixes, refusals;

    if (!b.miss.empty()) {
        t += "miss = " + toml_quote((const unsigned char *)b.miss.data(), b.miss.size()) + "\n";
    }
    if (b.font) {
        t += "font = " + std::to_string(b.font) + "\n";
    }
    for (const RecipeBook::Row &r : b.rows) {
        std::string pair = "  [" + std::to_string(r.base) + ", " + std::to_string(r.ingredient) + ", ";
        std::string who = template_name(r.base) + (r.ingredient ? " + " + template_name(r.ingredient) : "");

        if (r.refusal.empty()) {
            mixes += pair + std::to_string(r.result) + "], # " + who + " -> " + template_name(r.result) + "\n";
        } else {
            refusals +=
                    pair + toml_quote((const unsigned char *)r.refusal.data(), r.refusal.size()) + "], # " + who + "\n";
        }
    }
    if (!mixes.empty()) {
        t += "mixes = [\n" + mixes + "]\n";
    }
    if (!refusals.empty()) {
        t += "refusals = [\n" + refusals + "]\n";
    }
    return t;
}

std::string soulstone_to_toml(const std::set<int> &equipment)
{
    std::string t = "# what a soulstone puts its power into (item template numbers)\nequipment = [\n";

    for (int n : equipment) {
        t += "  " + std::to_string(n) + ", # " + template_name(n) + "\n";
    }
    return t + "]\n";
}

/* a template number in a recipe file: one of the templates being loaded */
bool recipe_template(const TomlValue &v, bool zero_ok, const std::map<size_t, struct item> &temps, int &out,
                     std::string &err)
{
    if (v.type != TomlValue::Type::integer || v.integer < 0 || v.integer >= MAXTITEM) {
        err = "expected an item template number";
        return false;
    }
    out = (int)v.integer;
    if (out == 0 && zero_ok) {
        return true;
    }
    if (!temps.count((size_t)out)) {
        err = "item template " + std::to_string(out) + " is not in use";
        return false;
    }
    return true;
}

bool book_from_toml(const TomlTable &t, RecipeBook &b, const std::map<size_t, struct item> &temps, std::string &err)
{
    for (const auto &kv : t) {
        const std::string &key = kv.first;
        const TomlValue &v = kv.second;

        if (key == "miss" && v.type == TomlValue::Type::string) {
            b.miss = v.string;
        } else if (key == "font" && v.type == TomlValue::Type::integer && v.integer >= 0 && v.integer < 256) {
            b.font = (int)v.integer;
        } else if ((key == "mixes" || key == "refusals") && v.type == TomlValue::Type::array) {
            bool refusal = key == "refusals";

            for (const TomlValue &row : v.array) {
                RecipeBook::Row r;

                if (row.type != TomlValue::Type::array || row.array.size() != 3) {
                    err = key + ": every row has three values";
                    return false;
                }
                if (!recipe_template(row.array[0], false, temps, r.base, err) ||
                    !recipe_template(row.array[1], true, temps, r.ingredient, err)) {
                    err = key + ": " + err;
                    return false;
                }
                if (refusal) {
                    if (row.array[2].type != TomlValue::Type::string || row.array[2].string.empty()) {
                        err = "refusals: the third value is what the user is told";
                        return false;
                    }
                    r.refusal = row.array[2].string;
                } else if (!recipe_template(row.array[2], false, temps, r.result, err)) {
                    err = "mixes: " + err;
                    return false;
                }
                if (b.find(r.base, r.ingredient)) {
                    err = key + ": " + std::to_string(r.base) + " + " + std::to_string(r.ingredient) +
                          " is there twice";
                    return false;
                }
                b.rows.push_back(r);
            }
        } else {
            err = "unknown key or wrong type: " + key + " (miss = text, font = number, mixes, refusals)";
            return false;
        }
    }
    std::sort(b.rows.begin(), b.rows.end(), [](const RecipeBook::Row &x, const RecipeBook::Row &y) {
        return x.base != y.base ? x.base < y.base : x.ingredient < y.ingredient;
    });
    return true;
}

bool soulstone_from_toml(const TomlTable &t, std::set<int> &equipment, const std::map<size_t, struct item> &temps,
                         std::string &err)
{
    for (const auto &kv : t) {
        if (kv.first != "equipment" || kv.second.type != TomlValue::Type::array) {
            err = "unknown key or wrong type: " + kv.first + " (equipment = [template numbers])";
            return false;
        }
        for (const TomlValue &v : kv.second.array) {
            int n;

            if (!recipe_template(v, false, temps, n, err)) {
                err = "equipment: " + err;
                return false;
            }
            if (!equipment.insert(n).second) {
                err = "equipment: " + std::to_string(n) + " is there twice";
                return false;
            }
        }
    }
    return true;
}

} // namespace

int dump_content(const char *dir_arg, DumpCounts &n_out)
{
    fs::path dir = dir_arg ? dir_arg : "content";
    std::error_code ec;
    int counts[6] = {};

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
                           to_toml((const unsigned char *)&x, item_record_fields, item_record_field_count);
        ok = write_text(dir / "item_templates" / (number(n, 4) + "-" + slug(x.name, sizeof(x.name)) + ".toml"), text);
        counts[1]++;
    }
    for (int n = 1; n < MAXITEM && ok; n++) {
        const struct item &x = game().world.items[n];

        if (!is_placed(n)) {
            continue;
        }
        std::string text = "# item " + std::to_string(n) + " at " + std::to_string(x.x) + "," + std::to_string(x.y) +
                           "\n" + to_toml((const unsigned char *)&x, item_record_fields, item_record_field_count);
        ok = write_text(dir / "items" / (number(n, 6) + "-" + slug(x.name, sizeof(x.name)) + ".toml"), text);
        counts[2]++;
    }
    for (int cy = 0; cy < CHUNKS_Y && ok; cy++) {
        for (int cx = 0; cx < CHUNKS_X && ok; cx++) {
            std::string layer[LAYERS];
            bool empty = true, zoned = false;

            for (int l = 0; l < LAYERS; l++) {
                layer[l] = std::string(LAYER_NAMES[l]) + " = [\n";
            }
            for (int y = 0; y < CHUNK; y++) {
                std::string row[LAYERS] = {"  [", "  [", "  [", "  ["};

                for (int x = 0; x < CHUNK; x++) {
                    const struct map &m = game().world.map[(size_t)(cx * CHUNK + x) + (size_t)(cy * CHUNK + y) * MAPX];
                    unsigned long long v[LAYERS] = {m.sprite, m.fsprite, m.flags & BUILT_FLAGS, m.zone};

                    for (int l = 0; l < LAYERS; l++) {
                        row[l] += (x ? ", " : "") + std::to_string(v[l]);
                        empty = empty && v[l] == 0;
                    }
                    zoned = zoned || m.zone != 0;
                }
                for (int l = 0; l < LAYERS; l++) {
                    layer[l] += row[l] + "],\n";
                }
            }
            if (empty) {
                continue;
            }
            char name[32];

            snprintf(name, sizeof(name), "%02d-%02d.toml", cx, cy);
            ok = write_text(dir / "map" / name,
                            "# map chunk " + std::to_string(cx) + "," + std::to_string(cy) + ": tiles x " +
                                    std::to_string(cx * CHUNK) + ".." + std::to_string(cx * CHUNK + CHUNK - 1) +
                                    ", y " + std::to_string(cy * CHUNK) + ".." +
                                    std::to_string(cy * CHUNK + CHUNK - 1) +
                                    " (each row x first); flags: the built-in bits 0-31" +
                                    (zoned ? "; zone: the weather zone" : "") + "\n" + layer[0] + "]\n" + layer[1] +
                                    "]\n" + layer[2] + "]\n" + (zoned ? layer[3] + "]\n" : ""));
            counts[3]++;
        }
    }
    for (auto &nb : game().recipes.books()) {
        ok = ok && write_text(dir / "recipes" / (std::string(nb.name) + ".toml"), book_to_toml(nb.name, *nb.book));
        counts[4]++;
    }
    ok = ok && write_text(dir / "recipes" / (std::string(SOULSTONE_FILE) + ".toml"),
                          soulstone_to_toml(game().recipes.soulstone_equipment));
    counts[4]++;
    for (const Zone &z : game().zones.list) {
        std::string text = "# weather zone " + std::to_string(z.id) +
                           "; effects = [kind, strength in percent] are always there; kinds: fog, clouds, rain, "
                           "snow;\n# spring/summer/autumn/winter = [weight, hours from, hours to, [kind, from, to]...] "
                           "per weather the zone may have\n# (a game hour is 200 real seconds; a weather with no "
                           "effects is clear skies)\nname = " +
                           toml_quote((const unsigned char *)z.name.data(), z.name.size()) + "\n";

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

        ok = ok &&
             write_text(dir / "zones" / (number((size_t)z.id, 5) + "-" + slug(z.name.c_str(), z.name.size()) + ".toml"),
                        text);
        counts[5]++;
    }
    storage().close();
    if (!ok) {
        fprintf(stderr, "merc-server: cannot write into %s\n", dir.c_str());
        return 1;
    }
    n_out = {counts[0], counts[1], counts[2], counts[3], counts[4], counts[5]};
    return 0;
}

int load_content(const char *dir_arg, LoadCounts &n_out)
{
    fs::path dir = dir_arg ? dir_arg : "content";
    std::map<size_t, fs::path> files[4], zone_files;
    std::map<size_t, struct character> ctemps;
    std::map<size_t, struct item> itemps, placed;
    std::map<size_t, Layers> chunks;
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
            !from_toml(t, (unsigned char *)&c, character_fields, character_field_count, err) || c.used == USE_EMPTY) {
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
            !from_toml(t, (unsigned char *)&x, item_record_fields, item_record_field_count, err) ||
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
                   !from_toml(t, (unsigned char *)&x, item_record_fields, item_record_field_count, err)) {
            why = err.c_str();
        } else if (x.used == USE_EMPTY || x.carried || (!x.x && !x.y) || x.x >= MAPX || x.y >= MAPY) {
            why = "a placed item must be in use, not carried, and on the map";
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
        Layers l;
        std::vector<int64_t> *dest[LAYERS] = {&l.sprite, &l.fsprite, &l.flags, &l.zone};
        bool ok = parse(kv.second, t);
        size_t layers = 3;

        for (int i = 0; i < LAYERS && ok; i++) {
            const TomlValue *v = toml_find(t, LAYER_NAMES[i]);

            if (i == 3 && !v) {
                dest[i]->assign((size_t)(CHUNK * CHUNK), 0);
                continue;
            }
            layers += i == 3;
            ok = v && v->type == TomlValue::Type::array;
            if (ok) {
                flatten(*v, *dest[i], ok);
            }
            ok = ok && dest[i]->size() == (size_t)(CHUNK * CHUNK);
            if (!ok && err.empty()) {
                err = std::string(LAYER_NAMES[i]) + ": expected 32 rows of 32 numbers";
            }
        }
        ok = ok && t.size() == layers;
        if (!ok) {
            fprintf(stderr, "merc-server: %s: %s\n", kv.second.c_str(),
                    err.empty() ? "only sprite, fsprite, flags and zone" : err.c_str());
            return 1;
        }
        chunks[kv.first] = std::move(l);
    }
    /* the weather zones: a file each; the number in its name is the zone's */
    Zones zones;
    for (auto &kv : zone_files) {
        TomlTable t;
        const TomlValue *name = nullptr, *effects = nullptr;
        const char *why = nullptr;
        Zone z;

        z.id = (int)kv.first;
        if (kv.first == 0 || kv.first > 65535) {
            why = "number out of range (1..65535)";
        } else if (!parse(kv.second, t)) {
            why = err.c_str();
        } else {
            name = toml_find(t, "name");
            effects = toml_find(t, "effects");
            size_t known = (name ? 1u : 0u) + (effects ? 1u : 0u);

            for (int sn = 0; sn < SEASONS; sn++) {
                known += toml_find(t, season_name((Season)sn)) ? 1u : 0u;
            }
            if (t.size() != known) {
                why = "only name, effects and the seasons' weather (spring, summer, autumn, winter)";
            } else if (!name || name->type != TomlValue::Type::string || name->string.empty()) {
                why = "name: a text is needed";
            } else if (effects && effects->type != TomlValue::Type::array) {
                why = "effects: a list of [kind, strength]";
            }
        }
        for (size_t i = 0; !why && effects && i < effects->array.size(); i++) {
            const TomlValue &row = effects->array[i];
            int kind = row.type == TomlValue::Type::array && row.array.size() == 2 &&
                                       row.array[0].type == TomlValue::Type::string
                               ? zone_effect_kind(row.array[0].string)
                               : 0;

            if (!kind) {
                why = "effects: each is [\"kind\", strength] with a known kind (fog)";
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
            fprintf(stderr, "merc-server: %s: %s\n", kv.second.c_str(), why);
            return 1;
        }
        std::sort(z.effects.begin(), z.effects.end(),
                  [](const ZoneEffect &a, const ZoneEffect &b) { return a.kind < b.kind; });
        z.name = name->string;
        zones.list.push_back(std::move(z));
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
            book_from_toml(t, *book, itemps, err);
        } else {
            soulstone_from_toml(t, recipes.soulstone_equipment, itemps, err);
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
       (new items fill the free numbers): the carried item moves to a free
       number outside the files' */
    for (auto &kv : placed) {
        if (Item((int)kv.first)->used != USE_EMPTY && !is_placed((int)kv.first)) {
            if (!move_carried_item((int)kv.first, placed)) {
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
                unsigned short sprite = it != chunks.end() ? (unsigned short)it->second.sprite[t] : 0;
                unsigned short fsprite = it != chunks.end() ? (unsigned short)it->second.fsprite[t] : 0;
                unsigned short zone = it != chunks.end() ? (unsigned short)it->second.zone[t] : 0;
                unsigned long long flags =
                        (m.flags & ~BUILT_FLAGS) |
                        (it != chunks.end() ? ((unsigned long long)it->second.flags[t] & BUILT_FLAGS) : 0);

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

        /* a spider web's or green ball's guards are the world's state, not content: the file has none, and
           forgetting the guards would leave them alive and make three new ones with every load */
        if (x.used != USE_EMPTY && x.driver == kv.second.driver &&
            (x.driver == IDR_SPIDERWEB || x.driver == IDR_GREENBALL)) {
            for (int g = 1; g < 4; g++) {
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
    n_out = {t_changed, t_deleted, m_changed, i_changed, i_removed, r_changed, z_changed};
    return 0; /* the world stays open */
}
