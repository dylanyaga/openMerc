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
#include <initializer_list>
#include <map>
#include <set>
#include <span>
#include <string>
#include <vector>

#include "storage/db/record_db.h"
#include "storage/db/record_fields.h"
#include "storage/record_toml.h"
#include "Common/area_text.h"
#include "Common/content_read.h"
#include "Common/content_text.h"
#include "Common/placed_item.h"
#include "Common/placed_npc.h"
#include "Common/recipe_text.h"
#include "Common/sprite_ids.h"
#include "Common/knowledge_text.h"
#include "Common/quest_text.h"
#include "Common/zone_text.h"
#include "Common/toml.h"
#include "storage/content.h"
#include "storage/content_files.h"
#include "core/server.h"
#include "game/characters/stat.h"
#include "app/app.h"
#include "app/game_net.h"
#include "storage/storage.h"
#include "game/world/recipes.h"
#include "game/quests/quest_items.h"
#include "game/quests/quests.h"
#include "game/items/item_data.h"

namespace fs = std::filesystem;

namespace {

const unsigned long long BUILT_FLAGS = 0xffffffffull; /* bits 0-31; 32+ are the effects' */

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

/* The texts of the files of records, whose sprites go by name. A sprite without one is a problem: problem() has the first,
   and none of the texts are any good then. */
class RecordTexts {
  public:
    std::string item_kind(int n, const struct item &x)
    {
        return record_toml("# item template " + std::to_string(n), item_table(x, "item template " + std::to_string(n)));
    }
    /* of a placed item: its kind, its place and what is its own; what changed in the game on top of that is the world's
       state. The whole record when it has no kind. */
    std::string placed_item(int n, const struct item &x);
    /* a character template's file, by its place in the content folder: a placed NPC's in npcs/, any other whole */
    std::pair<fs::path, std::string> character(int n, const struct character &c);

    const std::string &problem() const
    {
        return problem_;
    }

  private:
    SpriteIds ids_ = game().sprites.ids();
    std::string problem_;

    TomlTable named(TomlTable t, const RecordField *shape, size_t n, const std::string &whose)
    {
        std::string why;

        if (!sprites_to_names(t, shape, n, ids_, why) && problem_.empty()) {
            problem_ = whose + ": " + why;
        }
        return t;
    }
    TomlTable item_table(const struct item &x, const std::string &whose)
    {
        return named(record_table((const unsigned char *)&x, item_record_fields, item_content_field_count), item_record,
                     std::size(item_record), whose);
    }
};

std::string RecordTexts::placed_item(int n, const struct item &x)
{
    const std::string whose = "item " + std::to_string(n) + " at " + std::to_string(x.x) + "," + std::to_string(x.y);
    const std::string comment = "# " + whose;
    const TomlTable whole = item_table(x, whose);

    if (!x.temp || !ItemTemplate(x.temp).sane() || ItemTemplate(x.temp)->used == USE_EMPTY) {
        return record_toml(comment, whole);
    }
    return placed_toml(comment, placed_table(whole, x.own));
}

std::pair<fs::path, std::string> RecordTexts::character(int n, const struct character &c)
{
    const fs::path name = number(n, 4) + "-" + slug(c.name, sizeof(c.name)) + ".toml";
    const TomlTable whole =
            named(record_table((const unsigned char *)&c, character_fields, character_content_field_count),
                  character_record, std::size(character_record), "character template " + std::to_string(n));

    if (!c.temp || !CharTemplate(c.temp).sane() || CharTemplate(c.temp)->used == USE_EMPTY) {
        return {"char_templates" / name, record_toml("# character template " + std::to_string(n), whole)};
    }
    return {"npcs" / name,
            placed_toml("# NPC " + std::to_string(n) + " at " + std::to_string(c.x) + "," + std::to_string(c.y),
                        placed_npc_table(whole, c.own))};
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

bool open_world(void)
{
    app().config.load_quiet();
    if (!storage_select() || !storage().open()) {
        fprintf(stderr, "merc-server: cannot open the world\n");
        return false;
    }
    return true;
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

/* the character who has item `in`, in whatever place, has number `to` there from now on; false: nobody has it. With the
   same number twice it is only asked. */
bool held_as(int in, int to)
{
    for (Character c : Character::all()) {
        if (c.hand().holds(Item(in))) {
            c.hand().hold(Item(to));
            return true;
        }
        for (const std::span<unsigned int> place :
             std::initializer_list<std::span<unsigned int>>{c.rec().item, c.rec().worn, c.rec().spell, c.rec().depot}) {
            const auto slot = std::ranges::find(place, (unsigned)in);

            if (slot != place.end()) {
                *slot = (unsigned)to;
                return true;
            }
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

/* the item templates in the world, as the shared recipe code asks about them (for the comments of what is written) */
RecipeTemplates writing_templates()
{
    return {MAXTITEM, [](int n) { return n > 0 && n < MAXTITEM && ItemTemplate(n)->used != USE_EMPTY; }, template_name};
}

/* the names a quest file's comments have */
QuestWorld quest_names()
{
    return {.npc = nullptr,
            .kind = nullptr,
            .item = nullptr,
            .quest_item = nullptr,
            .placed_item = nullptr,
            .area = nullptr,
            .character_name = [](int n) { return std::string(CharTemplate(n).sane() ? CharTemplate(n)->name : ""); },
            .item_name = template_name};
}

/* the names a knowledge file's comments have */
KnowledgeNames knowledge_names()
{
    return {.npc = nullptr, .npc_name = quest_names().character_name};
}

TableNames table_names()
{
    return {.item = nullptr,
            .npc = nullptr,
            .item_name = template_name,
            .npc_name = quest_names().character_name,
            .sprite = nullptr};
}

/* the numbers that the map's files in <dir> get for the world's: those they have now stay */
bool map_numbers(const fs::path &dir, MapWriter &numbers, std::string &err)
{
    std::vector<bool> on_map(ITEM_SPRITE_MAX + 1);
    std::vector<int> used;
    MapLegend was;

    for (size_t t = 0; t < (size_t)MAPX * MAPY; t++) {
        const Tile at(t);

        on_map[at->sprite] = on_map[at->fsprite] = on_map[at->decor] = true;
    }
    for (int n = 1; n <= ITEM_SPRITE_MAX; n++) {
        if (on_map[(size_t)n]) {
            used.push_back(n);
        }
    }
    return read_map_legend(dir, was, err) && numbers.use(used, was, game().sprites.ids(), err);
}

/* how many files are other than they were, new or gone */
int files_changed(const std::map<std::string, std::string> &old_files,
                  const std::map<std::string, std::string> &new_files)
{
    int n = 0;

    for (const auto &[name, text] : new_files) {
        const auto old = old_files.find(name);

        n += old == old_files.end() || old->second != text;
    }
    for (const auto &[name, text] : old_files) {
        n += !new_files.count(name);
    }
    return n;
}

} // namespace

/* content as <files> have it: every text goes to a file beside its own first, so that a write that fails (disk full, no
   permission; false, the reason on stderr) changes nothing; then they take their places, and the .toml files that are
   not among them go: gone from the world, gone from the files */
static bool replace_files(const fs::path &dir, const std::map<fs::path, std::string> &files)
{
    const auto beside = [](const fs::path &p) {
        return fs::path(p.string() + ".tmp");
    };
    std::error_code ec;

    for (const char *sub : CONTENT_FOLDERS) {
        fs::create_directories(dir / sub, ec);
    }
    for (const auto &[path, text] : files) {
        if (!write_text(beside(path), text)) {
            fprintf(stderr, "merc-server: cannot write %s: %s; nothing was changed\n", beside(path).c_str(),
                    strerror(errno));
            for (const auto &f : files) {
                fs::remove(beside(f.first), ec);
            }
            return false;
        }
    }
    for (const auto &f : files) {
        fs::rename(beside(f.first), f.first, ec);
        if (ec) {
            fprintf(stderr, "merc-server: cannot replace %s: %s; the new text is in %s\n", f.first.c_str(),
                    ec.message().c_str(), beside(f.first).c_str());
            return false;
        }
    }
    for (const char *sub : CONTENT_FOLDERS) {
        for (const auto &e : fs::directory_iterator(dir / sub, ec)) {
            if (e.path().extension() == ".toml" && !files.count(e.path())) {
                fs::remove(e.path(), ec);
            }
        }
    }
    return true;
}

int dump_content(const char *dir_arg, DumpCounts &n_out)
{
    fs::path dir = dir_arg ? dir_arg : "content";
    DumpCounts wrote = {};

    if (!open_world()) {
        return 1;
    }
    std::map<fs::path, std::string> files;
    RecordTexts texts;
    MapWriter numbers;
    std::string wrong;

    if (!map_numbers(dir / "map", numbers, wrong)) {
        fprintf(stderr, "merc-server: %s; nothing was changed\n", wrong.c_str());
        storage().close();
        return 1;
    }
    for (int n = 0; n < MAXTCHARS; n++) {
        const struct character &c = game().world.char_templates[n];

        if (c.used == USE_EMPTY) {
            continue;
        }
        const auto [path, text] = texts.character(n, c);
        files[dir / path] = text;
        wrote.char_templates++;
    }
    for (int n = 0; n < MAXTITEM; n++) {
        const struct item &x = game().world.item_templates[n];

        if (x.used == USE_EMPTY) {
            continue;
        }
        files[dir / "item_templates" / (number(n, 4) + "-" + slug(x.name, sizeof(x.name)) + ".toml")] =
                texts.item_kind(n, x);
        wrote.item_templates++;
    }
    for (int n = 1; n < MAXITEM; n++) {
        const struct item &x = game().world.items[n];

        if (!is_placed(n)) {
            continue;
        }
        files[dir / "items" / (number(n, 6) + "-" + slug(x.name, sizeof(x.name)) + ".toml")] = texts.placed_item(n, x);
        wrote.items++;
    }
    for (int cy = 0; cy < CHUNKS_Y; cy++) {
        for (int cx = 0; cx < CHUNKS_X; cx++) {
            bool empty;
            const std::string text = chunk_toml(
                    cx, cy,
                    [&](int x, int y) {
                        const struct map &m =
                                game().world.map[(size_t)(cx * CHUNK + x) + (size_t)(cy * CHUNK + y) * MAPX];

                        return numbers.translate({m.sprite, m.fsprite, m.flags & BUILT_FLAGS, m.zone, m.decor,
                                                  m.decor_x, m.decor_y, m.item_x, m.item_y});
                    },
                    empty);

            if (empty) {
                continue;
            }
            files[dir / "map" / chunk_file_name(cx, cy)] = text;
            wrote.chunks++;
        }
    }
    if (!numbers.legend().empty()) {
        files[dir / "map" / MAP_LEGEND_FILE] = legend_toml(numbers.legend());
    }
    for (auto &nb : game().recipes.books()) {
        files[dir / "recipes" / (std::string(nb.name) + ".toml")] = book_toml(nb.name, *nb.book, writing_templates());
        wrote.recipe_files++;
    }
    files[dir / "recipes" / (std::string(SOULSTONE_FILE) + ".toml")] =
            soulstone_toml(game().recipes.soulstone_equipment, writing_templates());
    wrote.recipe_files++;
    for (const Zone &z : game().zones.list) {
        files[dir / "zones" / zone_file_name(z)] = zone_toml(z);
        wrote.zone_files++;
    }
    for (const Quest &q : game().quests->book.all()) {
        files[dir / "quests" / quest_file_name(q)] = quest_toml(q, quest_names());
        wrote.quests++;
    }
    for (const auto &[name, text] : knowledge_files(game().knowledge, knowledge_names())) {
        files[dir / "knowledge" / (name + ".toml")] = text;
        wrote.knowledge_files++;
    }
    for (const auto &[name, text] : table_files(game().tables, table_names())) {
        files[dir / "tables" / (name + ".toml")] = text;
        wrote.tables++;
    }
    files[dir / "areas.toml"] = areas_toml(game().areas.list);
    wrote.areas = (int)game().areas.list.size();
    storage().close();
    if (!texts.problem().empty()) {
        fprintf(stderr, "merc-server: %s; nothing was changed\n", texts.problem().c_str());
        return 1;
    }
    if (!replace_files(dir, files)) {
        return 1;
    }
    n_out = wrote;
    return 0;
}

namespace {

/* a content file's number may be taken by something a character carries
   (new items fill the free numbers), or by something loose: that one moves to a
   free number outside the files', in a running world also what someone dropped (it can be taken and is another thing);
   false (said in err): it is neither, or no number is free, and nothing has moved */
bool free_numbers(const ContentFiles &files, bool running, std::string &err)
{
    std::vector<int> taken, unused;

    for (auto &kv : files.items) {
        const Item here((int)kv.first);
        const bool dropped = running && here.has(IF_TAKE) && here->temp != kv.second.temp;

        if (here->used != USE_EMPTY && (dropped || !is_placed(here.nr()))) {
            taken.push_back(here.nr());
        }
    }
    for (int n = 1; n < MAXITEM && unused.size() < taken.size(); n++) {
        if (Item(n)->used == USE_EMPTY && !files.items.count((size_t)n)) {
            unused.push_back(n);
        }
    }
    for (size_t i = 0; i < taken.size(); i++) {
        if (i >= unused.size() || !(on_ground(Item(taken[i]).rec()) || held_as(taken[i], taken[i]))) {
            err = files.item_files.at((size_t)taken[i]).string() + ": item " + std::to_string(taken[i]) +
                  " is in use elsewhere (not carried by a character); give the file a free number";
            return false;
        }
    }
    for (size_t i = 0; i < taken.size(); i++) {
        if (on_ground(Item(taken[i]).rec())) {
            const Tile at(XY2M(Item(taken[i])->x, Item(taken[i])->y));

            if (at->it == (unsigned int)taken[i]) {
                at->it = (unsigned int)unused[i];
            }
        } else {
            held_as(taken[i], unused[i]);
        }
        Item(unused[i]).rec() = Item(taken[i]).rec();
        Item(taken[i]).rec() = {};
    }
    return true;
}

/* a kind that is placed: it stands somewhere, and comes back there */
bool is_npc(const struct character &c)
{
    return (c.flags & CF_RESPAWN) != 0;
}
bool is_npc(const struct item &)
{
    return false;
}

/* the files are the templates in use */
template <class Record, class Table>
void apply_templates(const std::map<size_t, Record> &from, Table &table, size_t max, const Field *fields, size_t count,
                     LoadCounts &n)
{
    for (size_t nr = 0; nr < max; nr++) {
        Record &r = table[nr];
        const auto it = from.find(nr);

        if (it != from.end()) {
            if (!same_record(&r, &it->second, fields, count)) {
                if (is_npc(it->second)) {
                    n.npcs_changed.push_back((int)nr);
                } else if (r.used != USE_EMPTY && is_npc(r)) {
                    n.npcs_gone.push_back((int)nr);
                }
                r = it->second;
                n.templates_changed++;
            }
        } else if (r.used != USE_EMPTY) {
            if (is_npc(r)) {
                n.npcs_gone.push_back((int)nr);
            }
            r.used = USE_EMPTY;
            n.templates_deleted++;
        }
    }
}

/* the map's built layers; a chunk without a file is bare */
void apply_map(const ContentFiles &files, LoadCounts &n)
{
    const ChunkTile bare;

    for (int k = 0; k < CHUNKS_X * CHUNKS_Y; k++) {
        int cx = k % CHUNKS_X, cy = k / CHUNKS_X;
        const auto it = files.chunks.find((size_t)k);
        bool changed = false;

        for (int y = 0; y < CHUNK; y++) {
            for (int x = 0; x < CHUNK; x++) {
                struct map &m = game().world.map[(size_t)(cx * CHUNK + x) + (size_t)(cy * CHUNK + y) * MAPX];
                size_t t = (size_t)(y * CHUNK + x);
                const ChunkTile &f = it != files.chunks.end() ? it->second[t] : bare;
                struct map built = m;

                built.sprite = (unsigned short)f.sprite;
                built.fsprite = (unsigned short)f.fsprite;
                built.zone = (unsigned short)f.zone;
                built.decor = (unsigned short)f.decor;
                built.decor_x = (signed char)f.decor_x;
                built.decor_y = (signed char)f.decor_y;
                built.item_x = (signed char)f.item_x;
                built.item_y = (signed char)f.item_y;
                built.flags = (m.flags & ~BUILT_FLAGS) | (f.flags & BUILT_FLAGS);
                if (memcmp(&built, &m, sizeof(m)) != 0) {
                    m = built;
                    changed = true;
                }
            }
        }
        n.chunks_changed += changed;
    }
}

/* the files are the placed items */
void apply_items(ContentFiles &files, bool running, LoadCounts &n)
{
    for (int nr = 1; nr < MAXITEM; nr++) {
        if (is_placed(nr) && !files.items.count((size_t)nr)) {
            struct item &x = game().world.items[nr];
            size_t m = (size_t)x.x + (size_t)x.y * MAPX;

            if (running && (x.flags & IF_TAKE)) {
                continue;
            }
            if (game().world.map[m].it == (unsigned int)nr) {
                game().world.map[m].it = 0;
            }
            x.used = USE_EMPTY;
            n.items_removed++;
        }
    }
    for (auto &kv : files.items) {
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
        if (same_record(&x, &kv.second, item_record_fields, item_content_field_count)) {
            x.own = kv.second.own; /* (a world from before the files said it) */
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
        n.items_changed++;
    }
}

/* something loose (in a running world: whatever can be taken) where a content item now lies moves to a free spot beside
   it (a tombstone's body with it) */
void uncover_loose(bool running)
{
    for (Item it : Item::all()) {
        if (!on_ground(it.rec())) {
            continue;
        }
        const Tile at(XY2M(it->x, it->y));
        if (at->it == (unsigned int)it.nr() || !(is_loose(it.rec(), at->flags) || (running && it.has(IF_TAKE)))) {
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
}

/* the files are the sprites' names, the recipes, the zones, the areas, the quests and what the NPCs know; what the players have done stays theirs */
void apply_rules(ContentFiles &files, LoadCounts &n)
{
    const auto now = game().recipes.books(), from = files.recipes.books();

    for (size_t b = 0; b < now.size(); b++) {
        n.recipe_files_changed += !(*now[b].book == *from[b].book);
    }
    if (files.sprites) {
        const SpriteTable &sprites = *files.sprites;

        n.sprites_found = true;
        n.sprites_changed = (int)std::ranges::count_if(
                sprites.names(), [](const auto &s) { return game().sprites.name(s.first) != s.second; });
        n.sprites_changed += (int)std::ranges::count_if(game().sprites.names(),
                                                        [&](const auto &s) { return sprites.name(s.first).empty(); });
        game().sprites = std::move(*files.sprites);
        if (n.sprites_changed) {
            forget_told_sprites();
        }
    }

    n.recipe_files_changed += game().recipes.soulstone_equipment != files.recipes.soulstone_equipment;
    game().recipes = std::move(files.recipes);

    for (const Zone &z : files.zones.list) {
        const Zone *old = game().zones.find(z.id);

        n.zones_changed += !old || !(*old == z);
    }
    for (const Zone &z : game().zones.list) {
        n.zones_changed += !files.zones.find(z.id);
    }
    game().zones = std::move(files.zones);

    if (files.areas) {
        n.areas_changed = !(game().areas.list == *files.areas);
        game().areas.list = std::move(*files.areas);
    }

    for (const Quest &q : files.quests.all()) {
        const Quest *old = game().quests->book.find(q.number);

        n.quests_changed += !old || !(*old == q);
    }
    for (const Quest &q : game().quests->book.all()) {
        n.quests_changed += !files.quests.find(q.number);
    }
    game().quests->book = std::move(files.quests);
    game().quests->log.forget_unknown(game().quests->book);
    sweep_quest_items();

    n.knowledge_changed = files_changed(knowledge_files(game().knowledge, {}), knowledge_files(files.knowledge, {}));
    game().knowledge = std::move(files.knowledge);
    n.tables_changed = files_changed(table_files(game().tables, {}), table_files(files.tables, {}));
    game().tables = std::move(files.tables);
}

} // namespace

bool load_content(const char *dir_arg, bool running, LoadCounts &n, std::string &err)
{
    const fs::path dir = dir_arg && *dir_arg ? dir_arg : "content";
    ContentFiles files;

    n = {};
    if (!fs::is_directory(dir)) {
        err = "no content directory " + dir.string() + " (make one with merc-server dump-content)";
        return false;
    }
    /* read and check everything before changing anything */
    if (!files.read(dir, err) || !free_numbers(files, running, err)) {
        return false;
    }
    for (auto &[nr, npc] : files.char_templates) {
        if (is_npc(npc)) {
            npc.points_tot = placed_npc_worth(npc); /* as when it comes: else every one that has would differ */
        }
    }
    apply_templates(files.char_templates, game().world.char_templates, MAXTCHARS, character_fields,
                    character_field_count, n);
    apply_templates(files.item_templates, game().world.item_templates, MAXTITEM, item_record_fields,
                    item_content_field_count, n);
    apply_map(files, n);
    apply_items(files, running, n);
    uncover_loose(running);
    apply_rules(files, n);
    return true;
}
