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
#include "Common/content_read.h"
#include "Common/area_text.h"
#include "Common/placed_item.h"
#include "Common/placed_npc.h"
#include "Common/recipe_text.h"
#include "Common/zone_text.h"
#include "world/knowledge.h"
#include "world/quests.h"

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

bool load_chunk(const fs::path &p, int cx, int cy, MapData &m, std::string &err)
{
    TomlTable t;
    std::vector<ChunkTile> tiles;
    std::string why;

    if (!read_table(p, t, err)) {
        return false;
    }
    if (!chunk_from_toml(t, tiles, why)) {
        err = p.string() + ": " + why;
        return false;
    }
    for (int ty = 0; ty < CHUNK; ty++) {
        for (int tx = 0; tx < CHUNK; tx++) {
            const ChunkTile &c = tiles[(size_t)(ty * CHUNK + tx)];
            Tile &tile = m.tiles[(size_t)(cx * CHUNK + tx) + (size_t)(cy * CHUNK + ty) * MAP_SIZE];

            tile.sprite = (uint16_t)c.sprite;
            tile.fsprite = (uint16_t)c.fsprite;
            tile.flags = (uint32_t)c.flags;
            tile.zone = (uint16_t)c.zone;
            tile.decor = (uint16_t)c.decor;
            tile.decor_x = (int8_t)c.decor_x;
            tile.decor_y = (int8_t)c.decor_y;
            tile.item_x = (int8_t)c.item_x;
            tile.item_y = (int8_t)c.item_y;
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
    family = family_of(table);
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

std::vector<int> MapData::placed_of(int number) const
{
    std::vector<int> out;

    for (size_t i = 0; i < items.size(); i++) {
        if (!items[i].deleted && table_int(items[i].table, "temp") == number) {
            out.push_back((int)i);
        }
    }
    return out;
}

std::vector<int> MapData::placed_npcs_of(int number) const
{
    std::vector<int> out;

    for (size_t i = 0; number && i < npcs.size(); i++) {
        if (!npcs[i].deleted && npcs[i].kind() == number) {
            out.push_back((int)i);
        }
    }
    return out;
}

int MapData::npc_index(int number) const
{
    for (size_t i = 0; i < npcs.size(); i++) {
        if (!npcs[i].deleted && npcs[i].number == number) {
            return (int)i;
        }
    }
    return -1;
}

/* the item a file's table describes: its kind's record and its own values, or, without a kind, the table as it is */
static bool whole_item(const TomlTable &file, const std::map<int64_t, const TomlTable *> &kinds, PlacedItem &it,
                       std::string &err)
{
    const int64_t number = placed_kind(file);

    if (!number) {
        it.table = file;
        return check_record(file, item_record, std::size(item_record), err);
    }
    const auto kind = kinds.find(number);

    if (kind == kinds.end()) {
        err = "temp: there is no item template " + std::to_string(number);
        return false;
    }
    return resolve_placed(file, *kind->second, it.table, it.own, err);
}

/* the character templates, then the placed NPCs, which are made whole from them */
static bool load_npcs(const fs::path &root, MapData &map, std::string &err)
{
    std::map<int64_t, const TomlTable *> kinds;
    std::vector<Npc> templates, placed;
    const auto read = [&](const char *folder, std::vector<Npc> &out, const auto &whole) {
        const std::vector<fs::path> files =
                fs::is_directory(root / folder) ? toml_files(root / folder) : std::vector<fs::path>();

        out.assign(files.size(), Npc());
        return parallel(
                files.size(),
                [&](size_t i, std::string &e) {
                    RecordFile rec;
                    Npc &n = out[i];

                    if (!read_record(files[i].string(), rec, e)) {
                        return false;
                    }
                    if (!whole(rec.table, n, e)) {
                        e = files[i].string() + ": " + e;
                        return false;
                    }
                    sscanf(files[i].filename().string().c_str(), "%d", &n.number);
                    n.comment = rec.comment;
                    n.file = std::string(folder) + "/" + files[i].filename().string();
                    n.sync();
                    return true;
                },
                err);
    };

    if (!read("char_templates", templates, [](const TomlTable &file, Npc &n, std::string &e) {
            n.table = file;
            if (n.kind()) {
                e = "temp: only a placed NPC (npcs/) has a kind";
                return false;
            }
            return check_record(file, character_record, std::size(character_record), e);
        })) {
        return false;
    }
    for (const Npc &n : templates) {
        kinds[n.number] = &n.table;
    }
    if (!read("npcs", placed, [&kinds](const TomlTable &file, Npc &n, std::string &e) {
            const auto kind = kinds.find(placed_kind(file));

            if (kind == kinds.end()) {
                e = "temp: there is no character template " + std::to_string(placed_kind(file));
                return false;
            }
            return resolve_placed_npc(file, *kind->second, n.table, n.own, e);
        })) {
        return false;
    }
    for (const Npc &n : placed) {
        if (kinds.count(n.number)) {
            err = (root / n.file).string() + ": number " + std::to_string(n.number) + " is also a character template's";
            return false;
        }
        if (!n.on_map()) {
            err = (root / n.file).string() + ": a placed NPC must stand on the map";
            return false;
        }
    }
    map.npcs = std::move(templates);
    map.npcs.insert(map.npcs.end(), placed.begin(), placed.end());
    std::sort(map.npcs.begin(), map.npcs.end(), [](const Npc &a, const Npc &b) { return a.number < b.number; });
    map.npc_at.assign((size_t)MAP_SIZE * MAP_SIZE, -1);
    for (size_t i = 0; i < map.npcs.size(); i++) {
        if (map.npcs[i].on_map()) {
            map.npc_at[(size_t)map.npcs[i].x + (size_t)map.npcs[i].y * MAP_SIZE] = (int)i;
        }
    }
    return true;
}

/* the small tables: a folder without them has none */
static bool load_tables(const fs::path &dir, GameTables &tables, std::string &err)
{
    std::error_code ec;

    tables = {};
    for (const auto &e : fs::directory_iterator(dir, ec)) {
        if (e.path().extension() != ".toml") {
            continue;
        }
        RecordFile file;
        std::string why;

        if (!read_record(e.path().string(), file, err)) {
            return false;
        }
        if (!read_table_file(e.path().stem().string(), file.table, {}, tables, why)) {
            err = e.path().string() + ": " + why;
            return false;
        }
    }
    return true;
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

        if (!parse_chunk_name(p.filename().string(), cx, cy)) {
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
            if (sscanf(p.filename().string().c_str(), "%d", &n) != 1) {
                err = p.string() + ": not a zone file name (NNNNN-name.toml)";
                return false;
            }
            Zone z;

            if (!zone_from_toml(t, n, z, err)) {
                err = p.string() + ": " + err;
                return false;
            }
            zones[n] = std::move(z);
        }
    }

    if (fs::is_directory(root / "item_templates")) {
        const std::vector<fs::path> files = toml_files(root / "item_templates");

        item_templates.assign(files.size(), ItemTemplate());
        if (!parallel(
                    files.size(),
                    [&](size_t i, std::string &e) {
                        RecordFile rec;

                        if (!read_record(files[i].string(), rec, e, item_record, std::size(item_record))) {
                            return false;
                        }
                        sscanf(files[i].filename().string().c_str(), "%d", &item_templates[i].number);
                        item_templates[i].name = table_string(rec.table, "name");
                        item_templates[i].file = files[i].filename().string();
                        item_templates[i].table = std::move(rec.table);
                        return true;
                    },
                    err)) {
            return false;
        }
    }
    /* the placed items */
    if (fs::is_directory(root / "items")) {
        const std::vector<fs::path> files = toml_files(root / "items");
        std::vector<PlacedItem> found(files.size());
        std::map<int64_t, const TomlTable *> kinds;

        for (const ItemTemplate &t : item_templates) {
            kinds[t.number] = &t.table;
        }

        if (!parallel(
                    files.size(),
                    [&](size_t i, std::string &e) {
                        RecordFile rec;
                        PlacedItem &it = found[i];

                        if (!read_record(files[i].string(), rec, e)) {
                            return false;
                        }
                        sscanf(files[i].filename().string().c_str(), "%d", &it.number);
                        if (!whole_item(rec.table, kinds, it, e)) {
                            e = files[i].string() + ": " + e;
                            return false;
                        }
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
        /* an item a player can pick up lies where players left it (the Temple of Skua's floor): the world's own
           layout has none. Studio does not load those; their numbers stay taken so a new item never gets one. */
        items.clear();
        loose_items = 0;
        loose_top = 0;
        for (PlacedItem &it : found) {
            if (table_int(it.table, "flags") & IF_TAKE) {
                loose_items++;
                loose_top = std::max(loose_top, it.number);
            } else {
                items.push_back(std::move(it));
            }
        }
        for (int i = 0; i < (int)items.size(); i++) {
            link_item(i);
        }
    }
    /* the named areas */
    areas = default_areas();
    if (fs::exists(root / "areas.toml")) {
        TomlTable t;
        std::string why;

        if (!read_table(root / "areas.toml", t, err)) {
            return false;
        }
        if (!areas_from_toml(t, MAP_SIZE, areas, why)) {
            err = (root / "areas.toml").string() + ": " + why;
            return false;
        }
        areas_from_file = true;
    }
    /* the recipes: a file per book and soulstone.toml */
    if (fs::is_directory(root / "recipes")) {
        std::set<int> have;
        const RecipeTemplates temps{MAXTITEM, [&have](int n) { return have.count(n) != 0; }, nullptr};

        for (const ItemTemplate &it : item_templates) {
            have.insert(it.number);
        }
        for (const fs::path &p : toml_files(root / "recipes")) {
            TomlTable t;
            std::string why;
            const std::string stem = p.stem().string();
            bool ok = read_table(p, t, err);
            RecipeBook *book = nullptr;

            if (!ok) {
                return false;
            }
            for (const Recipes::Named &nb : recipes.books()) {
                book = stem == nb.name ? nb.book : book;
            }
            if (book) {
                ok = book_from_toml(t, *book, temps, why);
            } else if (stem == SOULSTONE_FILE) {
                ok = soulstone_from_toml(t, recipes.soulstone_equipment, temps, why);
            } else {
                why = "not a recipe book";
                ok = false;
            }
            if (!ok) {
                err = p.string() + ": " + why;
                return false;
            }
        }
    }
    if (!load_npcs(root, *this, err) || !load_quests(root / "quests", quests, err) ||
        !load_knowledge(root / "knowledge", knowledge, err) || !load_tables(root / "tables", tables, err)) {
        return false;
    }
    load_seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    return true;
}

void sprite_usage(const MapData &map, std::vector<SpriteUse> &floors, std::vector<SpriteUse> &fsprites,
                  std::vector<SpriteUse> &decors)
{
    std::vector<int> f(65536, 0), o(65536, 0), d(65536, 0);

    for (const Tile &t : map.tiles) {
        f[t.sprite]++;
        o[t.fsprite]++;
        d[t.decor]++;
    }
    floors.clear();
    fsprites.clear();
    decors.clear();
    for (int nr = 1; nr < 65536; nr++) {
        if (f[(size_t)nr]) {
            floors.push_back({nr, f[(size_t)nr]});
        }
        if (o[(size_t)nr]) {
            fsprites.push_back({nr, o[(size_t)nr]});
        }
        if (d[(size_t)nr]) {
            decors.push_back({nr, d[(size_t)nr]});
        }
    }
    auto more = [](const SpriteUse &a, const SpriteUse &b) {
        return a.count != b.count ? a.count > b.count : a.sprite < b.sprite;
    };

    std::sort(floors.begin(), floors.end(), more);
    std::sort(fsprites.begin(), fsprites.end(), more);
    std::sort(decors.begin(), decors.end(), more);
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

int npc_sprite(const Npc &n)
{
    return n.sprite ? n.sprite + idle_sprite_offset(n.standing_dir()) : 0;
}
