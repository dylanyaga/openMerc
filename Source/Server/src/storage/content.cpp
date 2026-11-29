/*
 * dump-content / load-content (content.h).
 */
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <map>
#include <string>
#include <vector>

#include "storage/db/record_db.h"
#include "storage/db/record_fields.h"
#include "storage/toml.h"
#include "storage/content.h"
#include "core/server.h"
#include "app/app.h"
#include "app/game.h"
#include "storage/storage.h"

namespace fs = std::filesystem;

namespace {

const int CHUNK = 32;
const int CHUNKS_X = MAPX / CHUNK, CHUNKS_Y = MAPY / CHUNK;
const unsigned long long BUILT_FLAGS = 0xffffffffull; /* bits 0-31; 32+ are the effects' */
const char *const SUBDIRS[] = {"char_templates", "item_templates", "items", "map"};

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

struct Layers {
    std::vector<int64_t> sprite, fsprite, flags;
};

const char *const LAYER_NAMES[] = {"sprite", "fsprite", "flags"};

} // namespace

int cmd_dump_content(const char *dir_arg)
{
    fs::path dir = dir_arg ? dir_arg : "content";
    std::error_code ec;
    int counts[4] = {};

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
            std::string layer[3];
            bool empty = true;

            for (int l = 0; l < 3; l++) {
                layer[l] = std::string(LAYER_NAMES[l]) + " = [\n";
            }
            for (int y = 0; y < CHUNK; y++) {
                std::string row[3] = {"  [", "  [", "  ["};

                for (int x = 0; x < CHUNK; x++) {
                    const struct map &m = game().world.map[(size_t)(cx * CHUNK + x) + (size_t)(cy * CHUNK + y) * MAPX];
                    unsigned long long v[3] = {m.sprite, m.fsprite, m.flags & BUILT_FLAGS};

                    for (int l = 0; l < 3; l++) {
                        row[l] += (x ? ", " : "") + std::to_string(v[l]);
                        empty = empty && v[l] == 0;
                    }
                }
                for (int l = 0; l < 3; l++) {
                    layer[l] += row[l] + "],\n";
                }
            }
            if (empty) {
                continue;
            }
            char name[32];

            snprintf(name, sizeof(name), "%02d-%02d.toml", cx, cy);
            ok = write_text(dir / "map" / name, "# map chunk " + std::to_string(cx) + "," + std::to_string(cy) +
                                                        ": tiles x " + std::to_string(cx * CHUNK) + ".." +
                                                        std::to_string(cx * CHUNK + CHUNK - 1) + ", y " +
                                                        std::to_string(cy * CHUNK) + ".." +
                                                        std::to_string(cy * CHUNK + CHUNK - 1) +
                                                        " (each row x first); flags: the built-in bits 0-31\n" +
                                                        layer[0] + "]\n" + layer[1] + "]\n" + layer[2] + "]\n");
            counts[3]++;
        }
    }
    storage().close();
    if (!ok) {
        fprintf(stderr, "merc-server: cannot write into %s\n", dir.c_str());
        return 1;
    }
    printf("Wrote %d character templates, %d item templates, %d placed items and %d map chunks to %s.\n", counts[0],
           counts[1], counts[2], counts[3], dir.c_str());
    return 0;
}

int cmd_load_content(const char *dir_arg)
{
    fs::path dir = dir_arg ? dir_arg : "content";
    std::map<size_t, fs::path> files[4];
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
        !list_files(dir / "items", files[2], err) || !list_chunks(dir / "map", files[3], err)) {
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
        std::vector<int64_t> *dest[3] = {&l.sprite, &l.fsprite, &l.flags};
        bool ok = parse(kv.second, t);

        for (int i = 0; i < 3 && ok; i++) {
            const TomlValue *v = toml_find(t, LAYER_NAMES[i]);

            ok = v && v->type == TomlValue::Type::array;
            if (ok) {
                flatten(*v, *dest[i], ok);
            }
            ok = ok && dest[i]->size() == (size_t)(CHUNK * CHUNK);
            if (!ok && err.empty()) {
                err = std::string(LAYER_NAMES[i]) + ": expected 32 rows of 32 numbers";
            }
        }
        ok = ok && t.size() == 3;
        if (!ok) {
            fprintf(stderr, "merc-server: %s: %s\n", kv.second.c_str(),
                    err.empty() ? "only sprite, fsprite and flags" : err.c_str());
            return 1;
        }
        chunks[kv.first] = std::move(l);
    }

    if (!open_world()) {
        return 1;
    }
    for (auto &kv : placed) {
        if (game().world.items[kv.first].used != USE_EMPTY && !is_placed((int)kv.first)) {
            fprintf(stderr, "merc-server: %s: item %zu is in use elsewhere (carried); give the file a free number\n",
                    files[2][kv.first].c_str(), kv.first);
            storage().close();
            return 1;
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
                unsigned long long flags =
                        (m.flags & ~BUILT_FLAGS) |
                        (it != chunks.end() ? ((unsigned long long)it->second.flags[t] & BUILT_FLAGS) : 0);

                changed = changed || m.sprite != sprite || m.fsprite != fsprite || m.flags != flags;
                m.sprite = sprite;
                m.fsprite = fsprite;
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
    if (i_changed || i_removed || m_changed) {
        game().populator.init_lights(); /* item lights and indoor daylight from the new state */
        printf("\n");
    }
    storage().close();
    printf("Loaded %s: %d templates changed or added, %d deleted; %d map chunks changed; %d placed items changed or "
           "added, %d removed.\n",
           dir.c_str(), t_changed, t_deleted, m_changed, i_changed, i_removed);
    return 0;
}
