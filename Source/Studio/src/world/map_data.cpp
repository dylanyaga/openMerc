/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "world/map_data.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <sstream>
#include <thread>
#include "Common/toml.h"

namespace fs = std::filesystem;

namespace {

bool read_file(const fs::path &p, std::string &out)
{
    std::ifstream f(p, std::ios::binary);

    if (!f) {
        return false;
    }
    std::ostringstream ss;

    ss << f.rdbuf();
    out = ss.str();
    return true;
}

/* the file's table, or an error naming the file */
bool read_table(const fs::path &p, TomlTable &t, std::string &err)
{
    std::string text, why;

    if (!read_file(p, text)) {
        err = p.string() + ": cannot read";
        return false;
    }
    if (!toml_parse(text, t, why)) {
        err = p.string() + ": " + why;
        return false;
    }
    return true;
}

/* one 32 x 32 layer: fills field(tile) for each; false when the shape is wrong */
template <typename Set> bool read_layer(const TomlValue &v, Set set, std::string &why)
{
    if (v.type != TomlValue::Type::array || v.array.size() != (size_t)CHUNK) {
        why = "expected " + std::to_string(CHUNK) + " rows";
        return false;
    }
    for (int ty = 0; ty < CHUNK; ty++) {
        const TomlValue &row = v.array[(size_t)ty];

        if (row.type != TomlValue::Type::array || row.array.size() != (size_t)CHUNK) {
            why = "row " + std::to_string(ty) + ": expected " + std::to_string(CHUNK) + " numbers";
            return false;
        }
        for (int tx = 0; tx < CHUNK; tx++) {
            const TomlValue &n = row.array[(size_t)tx];

            if (n.type != TomlValue::Type::integer || n.integer < 0 || n.integer > 0xffffffffLL) {
                why = "row " + std::to_string(ty) + ": not a number";
                return false;
            }
            set(tx, ty, n.integer);
        }
    }
    return true;
}

bool load_chunk(const fs::path &p, int cx, int cy, MapData &m, std::string &err)
{
    TomlTable t;

    if (!read_table(p, t, err)) {
        return false;
    }
    struct Layer {
        const char *key;
        void (*set)(Tile &, int64_t);
    };
    static const Layer layers[] = {
            {"sprite", [](Tile &tile, int64_t v) { tile.sprite = (uint16_t)v; }},
            {"fsprite", [](Tile &tile, int64_t v) { tile.fsprite = (uint16_t)v; }},
            {"flags", [](Tile &tile, int64_t v) { tile.flags = (uint32_t)v; }},
            {"zone", [](Tile &tile, int64_t v) { tile.zone = (uint16_t)v; }},
    };

    for (const Layer &l : layers) {
        const TomlValue *v = toml_find(t, l.key);
        std::string why;

        if (!v) {
            continue; /* a layer may be left out: it is empty */
        }
        auto set = [&](int tx, int ty, int64_t n) {
            l.set(m.tiles[(size_t)(cx * CHUNK + tx) + (size_t)(cy * CHUNK + ty) * MAP_SIZE], n);
        };
        if (!read_layer(*v, set, why)) {
            err = p.string() + ": " + l.key + ": " + why;
            return false;
        }
    }
    return true;
}

/* runs job(i) for i in [0, n) on every core; the first error stops the rest */
template <typename Job> bool parallel(size_t n, Job job, std::string &err)
{
    std::atomic<size_t> next{0};
    std::atomic<bool> failed{false};
    std::mutex mu;
    auto worker = [&]() {
        for (;;) {
            const size_t i = next++;
            std::string e;

            if (i >= n || failed) {
                return;
            }
            if (!job(i, e)) {
                std::lock_guard<std::mutex> g(mu);
                if (!failed.exchange(true)) {
                    err = e;
                }
                return;
            }
        }
    };
    std::vector<std::thread> pool;
    const unsigned cores = std::max(1u, std::thread::hardware_concurrency());

    for (unsigned i = 0; i < cores; i++) {
        pool.emplace_back(worker);
    }
    for (std::thread &th : pool) {
        th.join();
    }
    return !failed;
}

std::vector<fs::path> toml_files(const fs::path &dir)
{
    std::vector<fs::path> out;
    std::error_code ec;

    for (const auto &e : fs::directory_iterator(dir, ec)) {
        if (e.path().extension() == ".toml") {
            out.push_back(e.path());
        }
    }
    std::sort(out.begin(), out.end());
    return out;
}

} // namespace

void PlacedItem::sync()
{
    x = (int)table_int(table, "x");
    y = (int)table_int(table, "y");
    sprite = (int)table_first(table, "sprite");
    name = table_string(table, "name");
}

void MapData::link_item(int index)
{
    PlacedItem &it = items[(size_t)index];
    int &head = first_item[(size_t)it.x + (size_t)it.y * MAP_SIZE];

    it.next = -1;
    if (head < 0) {
        head = index;
        return;
    }
    int last = head; /* at the end: the first file stays first */

    while (items[(size_t)last].next >= 0) {
        last = items[(size_t)last].next;
    }
    items[(size_t)last].next = index;
}

void MapData::unlink_item(int index)
{
    PlacedItem &it = items[(size_t)index];
    int &head = first_item[(size_t)it.x + (size_t)it.y * MAP_SIZE];

    if (head == index) {
        head = it.next;
    } else {
        for (int i = head; i >= 0; i = items[(size_t)i].next) {
            if (items[(size_t)i].next == index) {
                items[(size_t)i].next = it.next;
                break;
            }
        }
    }
    it.next = -1;
}

bool MapData::load(const std::string &dir, std::string &err)
{
    const auto start = std::chrono::steady_clock::now();
    const fs::path root(dir);

    if (!fs::is_directory(root / "map")) {
        err = (root / "map").string() + ": no such folder (is this the server's content folder?)";
        return false;
    }
    *this = MapData();

    /* the chunks: "CC-RR.toml" */
    struct Chunk {
        fs::path path;
        int cx, cy;
    };
    std::vector<Chunk> chunks;

    for (const fs::path &p : toml_files(root / "map")) {
        int cx, cy;
        char rest;

        if (sscanf(p.filename().c_str(), "%d-%d.tom%c", &cx, &cy, &rest) != 3 || cx < 0 || cy < 0 ||
            cx >= MAP_SIZE / CHUNK || cy >= MAP_SIZE / CHUNK) {
            err = p.string() + ": not a map chunk name (CC-RR.toml, 00..31)";
            return false;
        }
        chunks.push_back({p, cx, cy});
    }
    chunk_files = (int)chunks.size();
    if (!parallel(
                chunks.size(),
                [&](size_t i, std::string &e) {
                    return load_chunk(chunks[i].path, chunks[i].cx, chunks[i].cy, *this, e);
                },
                err)) {
        return false;
    }

    /* the zones: "NNNNN-name.toml" */
    if (fs::is_directory(root / "zones")) {
        for (const fs::path &p : toml_files(root / "zones")) {
            TomlTable t;
            int n;

            if (!read_table(p, t, err)) {
                return false;
            }
            if (sscanf(p.filename().c_str(), "%d", &n) != 1) {
                err = p.string() + ": not a zone file name (NNNNN-name.toml)";
                return false;
            }
            const TomlValue *name = toml_find(t, "name");

            zones[n] = name ? name->string : "";
        }
    }

    /* the placed items */
    if (fs::is_directory(root / "items")) {
        const std::vector<fs::path> files = toml_files(root / "items");
        std::vector<PlacedItem> found(files.size());

        if (!parallel(
                    files.size(),
                    [&](size_t i, std::string &e) {
                        RecordFile rec;
                        PlacedItem &it = found[i];

                        if (!read_record(files[i].string(), rec, e)) {
                            return false;
                        }
                        sscanf(files[i].filename().c_str(), "%d", &it.number);
                        it.table = std::move(rec.table);
                        it.file = files[i].filename().string();
                        it.sync();
                        if (!MapData::inside(it.x, it.y)) {
                            e = files[i].string() + ": the item is off the map";
                            return false;
                        }
                        return true;
                    },
                    err)) {
            return false;
        }
        items = std::move(found);
        for (int i = 0; i < (int)items.size(); i++) {
            link_item(i);
        }
    }
    if (fs::is_directory(root / "item_templates")) {
        const std::vector<fs::path> files = toml_files(root / "item_templates");

        item_templates.assign(files.size(), ItemTemplate());
        if (!parallel(
                    files.size(),
                    [&](size_t i, std::string &e) {
                        RecordFile rec;

                        if (!read_record(files[i].string(), rec, e)) {
                            return false;
                        }
                        sscanf(files[i].filename().c_str(), "%d", &item_templates[i].number);
                        item_templates[i].name = table_string(rec.table, "name");
                        item_templates[i].table = std::move(rec.table);
                        return true;
                    },
                    err)) {
            return false;
        }
    }
    npcs.clear();
    npc_at.assign((size_t)MAP_SIZE * MAP_SIZE, -1);
    if (fs::is_directory(root / "char_templates")) {
        const std::vector<fs::path> files = toml_files(root / "char_templates");

        npcs.assign(files.size(), Npc());
        if (!parallel(
                    files.size(),
                    [&](size_t i, std::string &e) {
                        RecordFile rec;

                        if (!read_record(files[i].string(), rec, e)) {
                            return false;
                        }
                        Npc &n = npcs[i];

                        sscanf(files[i].filename().c_str(), "%d", &n.number);
                        n.comment = rec.comment;
                        n.table = std::move(rec.table);
                        n.file = files[i].filename().string();
                        n.sync();
                        return true;
                    },
                    err)) {
            return false;
        }
        for (size_t i = 0; i < npcs.size(); i++) {
            if (npcs[i].on_map()) {
                npc_at[(size_t)npcs[i].x + (size_t)npcs[i].y * MAP_SIZE] = (int)i;
            }
        }
        for (const Npc &n : npcs) {
            npc_schema.learn(n.table);
        }
        npc_schema.finish();
    }
    for (const PlacedItem &it : items) {
        item_schema.learn(it.table);
    }
    for (const ItemTemplate &t : item_templates) {
        item_schema.learn(t.table);
    }
    item_schema.finish();

    load_seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    return true;
}

void sprite_usage(const MapData &map, std::vector<SpriteUse> &floors, std::vector<SpriteUse> &objects)
{
    std::vector<int> f(65536, 0), o(65536, 0);

    for (const Tile &t : map.tiles) {
        f[t.sprite]++;
        o[t.fsprite]++;
    }
    floors.clear();
    objects.clear();
    for (int nr = 1; nr < 65536; nr++) {
        if (f[(size_t)nr]) {
            floors.push_back({nr, f[(size_t)nr]});
        }
        if (o[(size_t)nr]) {
            objects.push_back({nr, o[(size_t)nr]});
        }
    }
    auto more = [](const SpriteUse &a, const SpriteUse &b) {
        return a.count != b.count ? a.count > b.count : a.sprite < b.sprite;
    };

    std::sort(floors.begin(), floors.end(), more);
    std::sort(objects.begin(), objects.end(), more);
}

void Npc::sync()
{
    x = (int)table_int(table, "x");
    y = (int)table_int(table, "y");
    sprite = (int)table_int(table, "sprite");
    dir = (int)table_int(table, "dir");
    name = table_string(table, "name");
}

int idle_sprite_offset(int dir)
{
    static const int offset[9] = {0,  24, 16, 0, 8,
                                  32, 40, 48, 56}; /* none, right, left, up, down, then the diagonals */

    return offset[dir >= 1 && dir <= 8 ? dir : 4];
}
