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

bool load_chunk(const fs::path &p, int cx, int cy, const MapReader &numbers, MapData &m, std::string &err)
{
    TomlTable t;
    std::vector<ChunkTile> tiles;
    std::string why;

    if (!read_table(p, t, err)) {
        return false;
    }
    if (!chunk_from_toml(t, tiles, why) || !numbers.translate(tiles, why)) {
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

/* a file with a record or a part of one, its sprites by number */
template <size_t N>
bool read_named(const fs::path &file, const RecordField (&fields)[N], const SpriteIds &ids, RecordFile &out,
                std::string &err)
{
    std::string why;

    if (!read_record(file.string(), out, err)) {
        return false;
    }
    if (!sprites_to_numbers(out.table, fields, N, ids, why)) {
        err = file.string() + ": " + why;
        return false;
    }
    return true;
}

bool read_legend(const fs::path &file, const SpriteIds &ids, MapLegend &legend, MapReader &numbers, std::string &err)
{
    TomlTable t;
    std::string why;

    if (fs::exists(file) && !read_table(file, t, err)) {
        return false;
    }
    if (!legend_from_toml(t, legend, why) || !numbers.use(legend, ids, why)) {
        err = file.string() + ": " + why;
        return false;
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
static bool load_npcs(const fs::path &root, const SpriteIds &ids, MapData &map, std::string &err)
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

                    if (!read_named(files[i], character_record, ids, rec, e)) {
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

/* the map's chunks: "CC-RR.toml" */
static bool load_chunks(const fs::path &dir, const SpriteIds &ids, MapData &map, std::string &err)
{
    struct Chunk {
        fs::path path;
        int cx, cy;
    };
    std::vector<Chunk> chunks;
    MapReader numbers;

    if (!read_legend(dir / MAP_LEGEND_FILE, ids, map.legend, numbers, err)) {
        return false;
    }
    for (const fs::path &p : toml_files(dir)) {
        int cx, cy;

        if (p.filename() == MAP_LEGEND_FILE) {
            continue;
        }
        if (!parse_chunk_name(p.filename().string(), cx, cy)) {
            err = p.string() + ": not a map chunk name (CC-RR.toml, 00..31)";
            return false;
        }
        chunks.push_back({p, cx, cy});
    }
    map.chunk_files = (int)chunks.size();
    return parallel(
            chunks.size(),
            [&](size_t i, std::string &e) {
                return load_chunk(chunks[i].path, chunks[i].cx, chunks[i].cy, numbers, map, e);
            },
            err);
}

/* the zones: "NNNNN-name.toml" */
static bool load_zones(const fs::path &dir, std::map<int, Zone> &zones, std::string &err)
{
    if (!fs::is_directory(dir)) {
        return true;
    }
    for (const fs::path &p : toml_files(dir)) {
        TomlTable t;
        Zone z;
        int n;

        if (!read_table(p, t, err)) {
            return false;
        }
        if (sscanf(p.filename().string().c_str(), "%d", &n) != 1) {
            err = p.string() + ": not a zone file name (NNNNN-name.toml)";
            return false;
        }
        if (!zone_from_toml(t, n, z, err)) {
            err = p.string() + ": " + err;
            return false;
        }
        zones[n] = std::move(z);
    }
    return true;
}

static bool load_item_templates(const fs::path &dir, const SpriteIds &ids, std::vector<ItemTemplate> &templates,
                                std::string &err)
{
    if (!fs::is_directory(dir)) {
        return true;
    }
    const std::vector<fs::path> files = toml_files(dir);

    templates.assign(files.size(), ItemTemplate());
    return parallel(
            files.size(),
            [&](size_t i, std::string &e) {
                RecordFile rec;
                ItemTemplate &t = templates[i];

                if (!read_named(files[i], item_record, ids, rec, e)) {
                    return false;
                }
                if (!check_record(rec.table, item_record, std::size(item_record), e)) {
                    e = files[i].string() + ": " + e;
                    return false;
                }
                sscanf(files[i].filename().string().c_str(), "%d", &t.number);
                t.name = table_string(rec.table, "name");
                t.file = files[i].filename().string();
                t.table = std::move(rec.table);
                return true;
            },
            err);
}

/* one placed item's file */
static bool load_item(const fs::path &file, const std::map<int64_t, const TomlTable *> &kinds, const SpriteIds &ids,
                      PlacedItem &it, std::string &err)
{
    RecordFile rec;

    if (!read_named(file, item_record, ids, rec, err)) {
        return false;
    }
    sscanf(file.filename().string().c_str(), "%d", &it.number);
    if (!whole_item(rec.table, kinds, it, err)) {
        err = file.string() + ": " + err;
        return false;
    }
    it.file = file.filename().string();
    it.sync();
    if (!MapData::inside(it.x, it.y)) {
        err = file.string() + ": the item is off the map";
        return false;
    }
    return true;
}

/* the placed items, made whole from the templates, which are loaded before */
static bool load_items(const fs::path &dir, const SpriteIds &ids, MapData &map, std::string &err)
{
    if (!fs::is_directory(dir)) {
        return true;
    }
    const std::vector<fs::path> files = toml_files(dir);
    std::vector<PlacedItem> found(files.size());
    std::map<int64_t, const TomlTable *> kinds;

    for (const ItemTemplate &t : map.item_templates) {
        kinds[t.number] = &t.table;
    }
    if (!parallel(
                files.size(), [&](size_t i, std::string &e) { return load_item(files[i], kinds, ids, found[i], e); },
                err)) {
        return false;
    }
    /* an item a player can pick up lies where players left it (the Temple of Skua's floor): the world's own
       layout has none. Studio does not load those; their numbers stay taken so a new item never gets one. */
    for (PlacedItem &it : found) {
        if (table_int(it.table, "flags") & IF_TAKE) {
            map.loose_items++;
            map.loose_top = std::max(map.loose_top, it.number);
        } else {
            map.items.push_back(std::move(it));
        }
    }
    for (int i = 0; i < (int)map.items.size(); i++) {
        map.link_item(i);
    }
    return true;
}

/* the named areas; without a file of them, the ones the game knows */
static bool load_areas(const fs::path &file, MapData &map, std::string &err)
{
    map.areas = default_areas();
    if (!fs::exists(file)) {
        return true;
    }
    TomlTable t;
    std::string why;

    if (!read_table(file, t, err)) {
        return false;
    }
    if (!areas_from_toml(t, MAP_SIZE, map.areas, why)) {
        err = file.string() + ": " + why;
        return false;
    }
    map.areas_from_file = true;
    return true;
}

/* the recipes: a file per book and soulstone.toml */
static bool load_recipes(const fs::path &dir, const std::vector<ItemTemplate> &templates, Recipes &recipes,
                         std::string &err)
{
    if (!fs::is_directory(dir)) {
        return true;
    }
    std::set<int> have;
    const RecipeTemplates temps{MAXTITEM, [&have](int n) { return have.count(n) != 0; }, nullptr};

    for (const ItemTemplate &it : templates) {
        have.insert(it.number);
    }
    for (const fs::path &p : toml_files(dir)) {
        TomlTable t;
        std::string why = "not a recipe book";
        const std::string stem = p.stem().string();
        bool ok = false;

        if (!read_table(p, t, err)) {
            return false;
        }
        if (stem == SOULSTONE_FILE) {
            ok = soulstone_from_toml(t, recipes.soulstone_equipment, temps, why);
        }
        for (const Recipes::Named &nb : recipes.books()) {
            if (stem == nb.name) {
                ok = book_from_toml(t, *nb.book, temps, why);
            }
        }
        if (!ok) {
            err = p.string() + ": " + why;
            return false;
        }
    }
    return true;
}

bool MapData::load(const std::string &dir, const SpriteIds &ids, std::string &err)
{
    const auto start = std::chrono::steady_clock::now();
    const fs::path root(dir);

    if (!fs::is_directory(root / "map")) {
        err = (root / "map").string() + ": no such folder (is this the server's content folder?)";
        return false;
    }
    *this = MapData();
    if (!load_chunks(root / "map", ids, *this, err) || !load_zones(root / "zones", zones, err) ||
        !load_item_templates(root / "item_templates", ids, item_templates, err) ||
        !load_items(root / "items", ids, *this, err) || !load_areas(root / "areas.toml", *this, err) ||
        !load_recipes(root / "recipes", item_templates, recipes, err) || !load_npcs(root, ids, *this, err) ||
        !load_quests(root / "quests", quests, err) || !load_knowledge(root / "knowledge", knowledge, err) ||
        !load_tables(root / "tables", tables, err)) {
        return false;
    }
    load_seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    return true;
}

bool names_known_sprites(const std::string &file, const SpriteIds &ids, std::string &err)
{
    const fs::path path(file);
    const std::string folder = path.parent_path().filename().string();
    MapLegend legend;
    MapReader numbers;
    RecordFile rec;

    if (path.filename() == MAP_LEGEND_FILE) {
        return read_legend(path, ids, legend, numbers, err);
    }
    if (folder == "items" || folder == "item_templates") {
        return read_named(path, item_record, ids, rec, err);
    }
    return (folder != "npcs" && folder != "char_templates") || read_named(path, character_record, ids, rec, err);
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
