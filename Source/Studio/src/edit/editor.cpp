/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "edit/editor.h"

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include "Common/area_text.h"
#include "Common/content_text.h"
#include "Common/flags.h"
#include "Common/ground.h"
#include "Common/recipe_text.h"
#include "Common/zone_text.h"
#include "edit/save_plan.h"
#include "world/chunk_writer.h"
#include "world/item_family.h"
#include "world/portals.h"
#include "world/record_file.h"
#include "world/template_filter.h"

namespace {
int index_of(int x, int y)
{
    return x + y * MAP_SIZE;
}
} // namespace

void Editor::mark(int index)
{
    const int c = (index % MAP_SIZE) / CHUNK + (index / MAP_SIZE) / CHUNK * CHUNKS;

    if (!dirty_chunk[(size_t)c]) {
        dirty_chunk[(size_t)c] = true;
        dirty_count++;
    }
    changed.push_back(index);
}

void Editor::change(int x, int y, Tile t)
{
    const int i = index_of(x, y);
    Tile &now = map.tiles[(size_t)i];

    if (now.sprite == t.sprite && now.fsprite == t.fsprite && now.zone == t.zone && now.flags == t.flags) {
        return;
    }
    current.tiles.push_back({i, now, t});
    now = t;
    mark(i);
}

void Brush::use_layer(Layer to)
{
    if ((to != Layer::Floor && to != Layer::Fsprite) || to == remembered) {
        return;
    }
    Memory &from = remembered == Layer::Floor ? floor_memory : fsprite_memory;
    Memory &into = to == Layer::Floor ? floor_memory : fsprite_memory;

    from.sprite = sprite;
    sprite = into.sprite;
    remembered = to;
}

void Editor::paint_tile(int x, int y)
{
    if (!MapData::inside(x, y)) {
        return;
    }
    Tile t = map.at(x, y);
    const int chosen = brush.sprite;

    if ((brush.layer == Layer::Floor || brush.layer == Layer::Fsprite) && !sprite_fits(brush.layer, chosen)) {
        return; /* a wall is no floor and a floor is no wall */
    }

    switch (brush.layer) {
    case Layer::Flags:
        if (brush.flag_on) {
            t.flags |= 1u << brush.flag_bit;
        } else {
            t.flags &= ~(1u << brush.flag_bit);
        }
        break;
    case Layer::Floor:
        t.sprite = (uint16_t)(brush.variants ? ground_variant(chosen, x, y,
                                                              [this](int n) { return (int)(rng() % (unsigned)n); })
                                             : chosen);
        break;
    case Layer::Fsprite:
        t.fsprite = (uint16_t)chosen;
        break;
    case Layer::Zone:
        t.zone = (uint16_t)brush.zone;
        break;
    }
    change(x, y, t);
}

void Editor::apply_brush(int x, int y)
{
    const int n = std::clamp(brush.size, 1, Brush::MAX_SIZE);

    for (int dy = -(n - 1) / 2; dy <= n / 2; dy++) {
        for (int dx = -(n - 1) / 2; dx <= n / 2; dx++) {
            paint_tile(x + dx, y + dy);
        }
    }
}

void Editor::commit()
{
    if (!current.empty()) {
        undo_stack.push_back(std::move(current));
        redo_stack.clear();
    }
    current = Step();
}

void Editor::begin_stroke()
{
    in_stroke = true;
    last_x = last_y = -1;
    current = Step();
}

void Editor::stroke_to(int x, int y)
{
    if (!in_stroke || !MapData::inside(x, y)) {
        return;
    }
    if (last_x < 0) {
        apply_brush(x, y);
    } else {
        /* every tile on the way from the last one, so a fast drag leaves no gaps */
        const int steps = std::max(std::abs(x - last_x), std::abs(y - last_y));

        for (int s = 1; s <= steps; s++) {
            apply_brush(last_x + (x - last_x) * s / steps, last_y + (y - last_y) * s / steps);
        }
    }
    last_x = x;
    last_y = y;
}

void Editor::end_stroke()
{
    if (in_stroke) {
        commit();
    }
    in_stroke = false;
}

void Editor::cancel_stroke()
{
    if (!in_stroke) {
        return;
    }
    const size_t before = undo_stack.size();

    end_stroke();
    if (undo_stack.size() > before && undo()) {
        redo_stack.pop_back();
    }
}

void Editor::paint_rect(int x0, int y0, int x1, int y1)
{
    current = Step();
    for (int y = std::max(std::min(y0, y1), 0); y <= std::min(std::max(y0, y1), MAP_SIZE - 1); y++) {
        for (int x = std::max(std::min(x0, x1), 0); x <= std::min(std::max(x0, x1), MAP_SIZE - 1); x++) {
            paint_tile(x, y);
        }
    }
    commit();
}

bool Editor::fill(int x, int y, std::string &err)
{
    if (!MapData::inside(x, y)) {
        return true;
    }
    auto key = [&](const Tile &t) -> uint32_t {
        switch (brush.layer) {
        case Layer::Flags:
            return t.flags >> brush.flag_bit & 1;
        case Layer::Floor:
            return t.sprite;
        case Layer::Fsprite:
            return t.fsprite;
        case Layer::Zone:
            return t.zone;
        }
        return 0;
    };
    const uint32_t wanted = key(map.at(x, y));
    std::vector<int> region, todo = {index_of(x, y)};
    std::vector<bool> seen((size_t)MAP_SIZE * MAP_SIZE, false);

    seen[(size_t)todo[0]] = true;
    while (!todo.empty()) {
        const int i = todo.back();
        const int tx = i % MAP_SIZE, ty = i / MAP_SIZE;

        todo.pop_back();
        region.push_back(i);
        if ((int)region.size() > FILL_LIMIT) {
            err = "the region is larger than " + std::to_string(FILL_LIMIT) + " tiles: nothing was changed";
            return false;
        }
        const int next[4][2] = {{tx - 1, ty}, {tx + 1, ty}, {tx, ty - 1}, {tx, ty + 1}};

        for (const auto &n : next) {
            if (MapData::inside(n[0], n[1]) && !seen[(size_t)index_of(n[0], n[1])] &&
                key(map.at(n[0], n[1])) == wanted) {
                seen[(size_t)index_of(n[0], n[1])] = true;
                todo.push_back(index_of(n[0], n[1]));
            }
        }
    }
    current = Step();
    for (int i : region) {
        paint_tile(i % MAP_SIZE, i / MAP_SIZE);
    }
    commit();
    return true;
}

bool Editor::sprite_fits(Layer layer, int sprite) const
{
    if (sprite <= 0 || sprite > 65535 || (layer != Layer::Floor && layer != Layer::Fsprite)) {
        return true;
    }
    if (usage.empty()) {
        usage.assign(65536, 0);
        for (const Tile &t : map.tiles) {
            usage[t.sprite] |= 1;
            usage[t.fsprite] |= 2;
        }
    }
    const unsigned char u = usage[(size_t)sprite];

    return layer == Layer::Floor ? !(u & 2) || (u & 1) : !(u & 1) || (u & 2);
}

void Editor::pick(int x, int y)
{
    if (!MapData::inside(x, y)) {
        return;
    }
    const Tile &t = map.at(x, y);

    switch (brush.layer) {
    case Layer::Flags:
        break; /* a flag is chosen by name */
    case Layer::Floor:
        brush.sprite = t.sprite;
        break;
    case Layer::Fsprite:
        brush.sprite = t.fsprite;
        break;
    case Layer::Zone:
        brush.zone = t.zone;
        break;
    }
}

void Editor::set_item(int index, const PlacedItem &state)
{
    PlacedItem &now = map.items[(size_t)index];

    changed.push_back(now.x + now.y * MAP_SIZE);
    if (!now.deleted) {
        map.unlink_item(index);
    }
    const std::string file = now.file; /* where it is on disk now, whatever the state says */

    now = state;
    now.file = file;
    now.next = -1;
    if (!now.deleted) {
        map.link_item(index);
    }
    changed.push_back(now.x + now.y * MAP_SIZE);
    dirty_items.insert(index);
}

void Editor::change_item(int index, PlacedItem after)
{
    current.items.push_back({index, map.items[(size_t)index], after});
    set_item(index, after);
}

void Editor::set_template(int index, const ItemTemplate &state)
{
    ItemTemplate &now = map.item_templates[(size_t)index];
    const std::string file = now.file; /* where it is on disk now, whatever the state says */

    now = state;
    now.file = file;
    dirty_templates.insert(index);
}

void Editor::change_template(int index, ItemTemplate after)
{
    current.templates.push_back({index, map.item_templates[(size_t)index], after});
    set_template(index, after);
}

bool Editor::undo()
{
    if (undo_stack.empty()) {
        return false;
    }
    Step step = std::move(undo_stack.back());

    undo_stack.pop_back();
    for (size_t i = step.tiles.size(); i-- > 0;) {
        map.tiles[(size_t)step.tiles[i].index] = step.tiles[i].before;
        mark(step.tiles[i].index);
    }
    for (size_t i = step.items.size(); i-- > 0;) {
        set_item(step.items[i].index, step.items[i].before);
    }
    for (size_t i = step.npcs.size(); i-- > 0;) {
        set_npc(step.npcs[i].index, step.npcs[i].before);
    }
    for (size_t i = step.templates.size(); i-- > 0;) {
        set_template(step.templates[i].index, step.templates[i].before);
    }
    if (step.areas_touched) {
        map.areas = step.areas_before;
        areas_dirty = true;
    }
    if (step.recipes_touched) {
        map.recipes = step.recipes_before;
    }
    if (step.zones_touched) {
        map.zones = step.zones_before;
    }
    redo_stack.push_back(std::move(step));
    return true;
}

bool Editor::redo()
{
    if (redo_stack.empty()) {
        return false;
    }
    Step step = std::move(redo_stack.back());

    redo_stack.pop_back();
    for (const TileChange &c : step.tiles) { /* forward: later changes of a tile win */
        map.tiles[(size_t)c.index] = c.after;
        mark(c.index);
    }
    for (const ItemChange &c : step.items) {
        set_item(c.index, c.after);
    }
    for (const NpcChange &c : step.npcs) {
        set_npc(c.index, c.after);
    }
    for (const TemplateChange &c : step.templates) {
        set_template(c.index, c.after);
    }
    if (step.areas_touched) {
        map.areas = step.areas_after;
        areas_dirty = true;
    }
    if (step.recipes_touched) {
        map.recipes = step.recipes_after;
    }
    if (step.zones_touched) {
        map.zones = step.zones_after;
    }
    undo_stack.push_back(std::move(step));
    return true;
}

bool Editor::area_ok(const Area &a, std::string &err)
{
    if (a.x1 < 0 || a.y1 < 0 || a.x2 >= MAP_SIZE || a.y2 >= MAP_SIZE || a.x1 > a.x2 || a.y1 > a.y2) {
        err = "the corners must lie on the map, from the top left to the bottom right";
    } else if (a.name.empty() || a.name.size() > AREA_NAME_MAX) {
        err = "a name of 1 to " + std::to_string(AREA_NAME_MAX) + " bytes is needed";
    } else if (a.flag < 0 || a.flag >= AREA_HOWS) {
        err = "how is 0..3";
    } else {
        return true;
    }
    return false;
}

namespace {

/* the item templates as the recipe files see them */
struct TemplateNames {
    std::set<int> have;
    std::map<int, std::string> names;

    explicit TemplateNames(const MapData &map)
    {
        for (const ItemTemplate &t : map.item_templates) {
            have.insert(t.number);
            names[t.number] = t.name;
        }
    }
    RecipeTemplates templates()
    {
        return {MAX_ITEM_TEMPLATES, [this](int n) { return have.count(n) != 0; },
                [this](int n) {
                    auto f = names.find(n);

                    return f == names.end() ? std::string() : f->second;
                }};
    }
};

bool same_recipes(Recipes a, Recipes b)
{
    if (a.soulstone_equipment != b.soulstone_equipment) {
        return false;
    }
    const std::vector<Recipes::Named> ba = a.books(), bb = b.books();

    for (size_t i = 0; i < ba.size(); i++) {
        if (!(*ba[i].book == *bb[i].book)) {
            return false;
        }
    }
    return true;
}

} // namespace

bool Editor::recipes_changed() const
{
    return !same_recipes(map.recipes, recipes_saved);
}

bool Editor::edit_recipes(const Recipes &after, std::string &err)
{
    TemplateNames names(map);
    const RecipeTemplates temps = names.templates();
    Recipes check = after;

    for (const Recipes::Named &nb : check.books()) { /* what would be written must read back */
        TomlTable t;
        RecipeBook again;
        std::string why;

        if (!toml_parse(book_toml(nb.name, *nb.book, temps), t, why) || !book_from_toml(t, again, temps, why)) {
            err = std::string(nb.name) + ": " + why;
            return false;
        }
    }
    {
        TomlTable t;
        std::set<int> again;
        std::string why;

        if (!toml_parse(soulstone_toml(after.soulstone_equipment, temps), t, why) ||
            !soulstone_from_toml(t, again, temps, why)) {
            err = std::string("soulstone: ") + why;
            return false;
        }
    }
    if (same_recipes(after, map.recipes)) {
        return true;
    }
    current = Step();
    current.recipes_touched = true;
    current.recipes_before = map.recipes;
    current.recipes_after = after;
    map.recipes = after;
    commit();
    return true;
}

std::vector<std::string> Editor::unsaved_files() const
{
    std::vector<std::string> out;
    char buf[64];

    for (int c = 0; c < CHUNKS * CHUNKS; c++) {
        if (dirty_chunk[(size_t)c]) {
            snprintf(buf, sizeof(buf), "map/%02d-%02d.toml", c % CHUNKS, c / CHUNKS);
            out.push_back(buf);
        }
    }
    for (int i : dirty_items) {
        const PlacedItem &it = map.items[(size_t)i];

        out.push_back((it.deleted ? "item removed " : "item ") + std::to_string(it.number) + ": " + it.name);
    }
    for (int i : dirty_templates) {
        const ItemTemplate &t = map.item_templates[(size_t)i];

        out.push_back((t.deleted ? "item template removed " : "item template ") + std::to_string(t.number) + ": " +
                      t.name);
    }
    for (int i : dirty_npcs) {
        const Npc &n = map.npcs[(size_t)i];

        out.push_back((n.deleted ? "NPC removed " : "NPC ") + std::to_string(n.number) + ": " + n.name);
    }
    if (areas_dirty) {
        out.push_back("areas.toml");
    }
    if (recipes_changed()) {
        out.push_back("recipes");
    }
    for (const auto &kv : map.zones) {
        const auto was = zones_saved.find(kv.first);

        if (was == zones_saved.end() || !(was->second == kv.second)) {
            out.push_back("zone " + std::to_string(kv.first) + ": " + kv.second.name);
        }
    }
    for (const auto &kv : zones_saved) {
        if (!map.zones.count(kv.first)) {
            out.push_back("zone removed " + std::to_string(kv.first) + ": " + kv.second.name);
        }
    }
    return out;
}

bool Editor::edit_zone(int id, const Zone &after, std::string &err)
{
    Zone z = after;

    z.id = id;
    TomlTable t;
    Zone again;
    std::string why;

    if (id < 1 || id > 65535) {
        err = "a zone number is 1 to 65535";
        return false;
    }
    if (!toml_parse(zone_toml(z), t, why) || !zone_from_toml(t, id, again, why)) { /* what is written must read back */
        err = why;
        return false;
    }
    const auto old = map.zones.find(id);

    if (old != map.zones.end() && old->second == again) {
        return true;
    }
    current = Step();
    current.zones_touched = true;
    current.zones_before = map.zones;
    map.zones[id] = again;
    current.zones_after = map.zones;
    commit();
    return true;
}

bool Editor::delete_zone(int id, std::string &err)
{
    if (!map.zones.count(id)) {
        return true;
    }
    int used = 0;

    for (const Tile &t : map.tiles) {
        used += t.zone == id;
    }
    if (used) {
        err = "zone " + std::to_string(id) + " is still painted on " + std::to_string(used) + " tiles";
        return false;
    }
    current = Step();
    current.zones_touched = true;
    current.zones_before = map.zones;
    map.zones.erase(id);
    current.zones_after = map.zones;
    commit();
    return true;
}

int Editor::next_zone() const
{
    int n = 1;

    while (map.zones.count(n)) {
        n++;
    }
    return n;
}

void Editor::set_areas(std::vector<Area> after)
{
    current = Step();
    current.areas_touched = true;
    current.areas_before = map.areas;
    current.areas_after = after;
    map.areas = std::move(after);
    areas_dirty = true;
    commit();
}

bool Editor::edit_area(int index, const Area &a, std::string &err)
{
    if (index < 0 || index >= (int)map.areas.size()) {
        err = "no such area";
        return false;
    }
    if (!area_ok(a, err)) {
        return false;
    }
    if (map.areas[(size_t)index] == a) {
        return true;
    }
    std::vector<Area> after = map.areas;

    after[(size_t)index] = a;
    set_areas(std::move(after));
    return true;
}

int Editor::add_area(const Area &a, std::string &err)
{
    if (!area_ok(a, err)) {
        return -1;
    }
    std::vector<Area> after = map.areas;

    after.push_back(a);
    set_areas(std::move(after));
    return (int)map.areas.size() - 1;
}

bool Editor::delete_area(int index)
{
    if (index < 0 || index >= (int)map.areas.size()) {
        return false;
    }
    std::vector<Area> after = map.areas;

    after.erase(after.begin() + index);
    set_areas(std::move(after));
    return true;
}

void Editor::set_npc(int index, const Npc &state)
{
    Npc &now = map.npcs[(size_t)index];

    if (now.on_map()) {
        changed.push_back(now.x + now.y * MAP_SIZE);
        int &at = map.npc_at[(size_t)now.x + (size_t)now.y * MAP_SIZE];

        if (at == index) {
            at = -1;
        }
    }
    const std::string file = now.file;

    now = state;
    now.file = file;
    if (now.on_map()) {
        map.npc_at[(size_t)now.x + (size_t)now.y * MAP_SIZE] = index;
        changed.push_back(now.x + now.y * MAP_SIZE);
    }
    dirty_npcs.insert(index);
}

void Editor::change_npc(int index, Npc after)
{
    current.npcs.push_back({index, map.npcs[(size_t)index], after});
    set_npc(index, after);
}

bool Editor::can_place_npc(int index, int x, int y, std::string &err) const
{
    if (x == 0 && y == 0) {
        return true; /* off the map */
    }
    if (!MapData::inside(x, y) || x == 0 || y == 0) {
        err = "an NPC must stand on the map";
        return false;
    }
    const int at = map.npc_at[(size_t)x + (size_t)y * MAP_SIZE];

    if (at >= 0 && at != index) {
        err = "another NPC is on that tile";
        return false;
    }
    return true;
}

void Editor::place_npc(Npc &n, int x, int y) const
{
    table_set(n.table, "x", int_value(x));
    table_set(n.table, "y", int_value(y));
    /* the server respawns a character at its template's place: on the map it does, off the map it must not */
    const int64_t flags = n.flags();

    table_set(n.table, "flags", int_value(x > 0 ? flags | Npc::CF_RESPAWN_BIT : flags & ~Npc::CF_RESPAWN_BIT));
    map.npc_schema.sort(n.table);
    n.sync();
}

bool Editor::move_npc(int index, int x, int y, std::string &err)
{
    Npc n = map.npcs[(size_t)index];

    if ((n.x == x && n.y == y && n.on_map()) || (x == 0 && y == 0 && !n.on_map() && n.x == 0)) {
        return true;
    }
    if (!can_place_npc(index, x, y, err)) {
        return false;
    }
    place_npc(n, x, y);
    current = Step();
    change_npc(index, n);
    commit();
    return true;
}

bool Editor::replace_npc(int index, const TomlTable &fields, std::string &err)
{
    Npc n = map.npcs[(size_t)index];

    n.table = fields;
    map.npc_schema.sort(n.table);
    n.sync();
    if (!can_place_npc(index, n.x, n.y, err)) {
        return false;
    }
    RecordFile now_rec, new_rec;

    now_rec.table = map.npcs[(size_t)index].table;
    new_rec.table = n.table;
    if (record_text(now_rec) == record_text(new_rec)) {
        return true;
    }
    current = Step();
    change_npc(index, n);
    commit();
    return true;
}

bool Editor::set_npc_fields(const std::vector<int> &npcs, const TomlTable &set, std::string &err)
{
    std::vector<std::pair<int, Npc>> made;

    for (int index : npcs) {
        if (index < 0 || index >= (int)map.npcs.size() || map.npcs[(size_t)index].deleted) {
            continue;
        }
        Npc n = map.npcs[(size_t)index];

        for (const auto &kv : set) {
            table_set(n.table, kv.first, kv.second);
        }
        map.npc_schema.sort(n.table);
        n.sync();
        if (!can_place_npc(index, n.x, n.y, err)) {
            return false;
        }
        made.emplace_back(index, std::move(n));
    }
    current = Step();
    for (auto &m : made) {
        change_npc(m.first, m.second);
    }
    commit();
    return true;
}

int Editor::new_npc(Npc n, int x, int y, std::string &err)
{
    int top = 0;

    for (const Npc &o : map.npcs) {
        top = std::max(top, o.number);
    }
    if (top + 1 > MAX_TCHAR_NUMBER) {
        err = "no character template number is free";
        return -1;
    }
    if (!can_place_npc(-1, x, y, err)) {
        return -1;
    }
    n.number = top + 1;
    n.file.clear();
    n.deleted = false;
    n.comment = "# character template " + std::to_string(n.number);
    place_npc(n, x, y);
    Npc placeholder;

    placeholder.number = n.number;
    placeholder.deleted = true;
    map.npcs.push_back(placeholder);
    change_npc((int)map.npcs.size() - 1, n);
    return (int)map.npcs.size() - 1;
}

int Editor::add_npc(int source, int x, int y, std::string &err)
{
    if (source < 0 || source >= (int)map.npcs.size() || map.npcs[(size_t)source].deleted) {
        err = "no such template";
        return -1;
    }
    current = Step();
    const int made = new_npc(map.npcs[(size_t)source], x, y, err);

    commit();
    return made;
}

int Editor::add_char_template(const TomlTable &fields, std::string &err)
{
    int top = 0;

    for (const Npc &o : map.npcs) {
        top = std::max(top, o.number);
    }
    if (top + 1 > MAX_TCHAR_NUMBER) {
        err = "no character template number is free";
        return -1;
    }
    Npc n;

    n.number = top + 1;
    n.comment = "# character template " + std::to_string(n.number);
    n.table = fields;
    table_set(n.table, "used", int_value(1));
    std::erase_if(n.table, [](const auto &kv) { return kv.first == "x" || kv.first == "y"; });
    table_set(n.table, "flags", int_value(table_int(n.table, "flags") & ~(int64_t)16)); /* CF_RESPAWN */
    map.npc_schema.sort(n.table);
    n.sync();
    Npc placeholder;

    placeholder.number = n.number;
    placeholder.deleted = true;
    current = Step();
    map.npcs.push_back(placeholder);
    change_npc((int)map.npcs.size() - 1, n);
    commit();
    return (int)map.npcs.size() - 1;
}

int Editor::duplicate_npc(int index, std::string &err)
{
    const Npc n = map.npcs[(size_t)index];

    for (int r = 1; r <= 4; r++) {
        for (int dy = -r; dy <= r; dy++) {
            for (int dx = -r; dx <= r; dx++) {
                std::string ignored;

                if (std::max(std::abs(dx), std::abs(dy)) == r && MapData::inside(n.x + dx, n.y + dy) &&
                    can_place_npc(-1, n.x + dx, n.y + dy, ignored)) {
                    return add_npc(index, n.x + dx, n.y + dy, err);
                }
            }
        }
    }
    err = "no free tile within 4 tiles";
    return -1;
}

int Editor::next_item_number() const
{
    int top = map.loose_top;

    for (const PlacedItem &i : map.items) {
        top = std::max(top, i.number);
    }
    return top + 1;
}

int Editor::new_item(PlacedItem it)
{
    map.items.push_back(PlacedItem());
    map.items.back().deleted = true; /* the placeholder: undo returns to it */
    map.items.back().number = it.number;
    change_item((int)map.items.size() - 1, it);
    return (int)map.items.size() - 1;
}

bool Editor::place_ok(int index, int x, int y, std::string &err) const
{
    if (!MapData::inside(x, y) || (x == 0 && y == 0)) {
        err = "an item must stand on the map, not on tile 0,0";
        return false;
    }
    for (int i = map.item_at(x, y); i >= 0; i = map.items[(size_t)i].next) {
        if (i != index) {
            err = "another item is on that tile";
            return false;
        }
    }
    return true;
}

bool Editor::move_item(int index, int x, int y, std::string &err)
{
    PlacedItem it = map.items[(size_t)index];

    if (it.deleted || (it.x == x && it.y == y)) {
        return true;
    }
    if (!place_ok(index, x, y, err)) {
        return false;
    }
    /* a ladder keeps a step from itself: moved, it still leads to the same place */
    const Destination leads = destination_of(it.table, it.x, it.y);

    table_set(it.table, "x", int_value(x));
    table_set(it.table, "y", int_value(y));
    if (leads.kind == DestKind::Relative) {
        set_destination(it.table, x, y, leads.x, leads.y);
    }
    it.sync();
    current = Step();
    change_item(index, it);
    commit();
    return true;
}

bool Editor::delete_item(int index)
{
    PlacedItem it = map.items[(size_t)index];

    if (it.deleted) {
        return false;
    }
    it.deleted = true;
    current = Step();
    change_item(index, it);
    commit();
    return true;
}

namespace {

/* a new item's number: above every number in use in the files */
int next_number(const MapData &map)
{
    int top = 0;

    for (const PlacedItem &it : map.items) {
        top = std::max(top, it.number);
    }
    return top + 1;
}

} // namespace

int Editor::duplicate_item(int index, std::string &err)
{
    PlacedItem it = map.items[(size_t)index];
    const int number = next_number(map);

    if (number > MAX_ITEM_NUMBER) {
        err = "no item number is free";
        return -1;
    }
    for (int r = 1; r <= 4; r++) { /* the nearest free tile, ring by ring */
        for (int dy = -r; dy <= r; dy++) {
            for (int dx = -r; dx <= r; dx++) {
                std::string ignored;

                if (std::max(std::abs(dx), std::abs(dy)) != r || !place_ok(-1, it.x + dx, it.y + dy, ignored)) {
                    continue;
                }
                table_set(it.table, "x", int_value(it.x + dx));
                table_set(it.table, "y", int_value(it.y + dy));
                it.sync();
                it.number = number;
                it.file.clear();
                it.deleted = false;
                map.items.push_back(PlacedItem());
                map.items.back().deleted = true; /* the placeholder: undo returns to it */
                map.items.back().number = number;
                current = Step();
                change_item((int)map.items.size() - 1, it);
                commit();
                return (int)map.items.size() - 1;
            }
        }
    }
    err = "no free tile within 4 tiles";
    return -1;
}

namespace {

#define ITEM_FLAG_BIT(name, bit, meaning) constexpr unsigned long long IF_##name = 1ull << (bit);
ITEM_FLAG_LIST(ITEM_FLAG_BIT)
#undef ITEM_FLAG_BIT

} // namespace

bool Editor::is_fixture(const ItemTemplate &t)
{
    return ::is_fixture(t);
}

/* a new pentagram: the next number after those on the map and the builder's level; its temp stays 0 so a reset
   keeps it (as build mode does) */
void Editor::number_pentagram(TomlTable &fields) const
{
    int64_t most = 0;

    for (const PlacedItem &p : map.items) {
        if (!p.deleted && table_int(p.table, "driver") == driver::PENTAGRAM) {
            most = std::max(most, item_slot(p.table, PENTA_NUMBER));
        }
    }
    set_item_slot(fields, PENTA_NUMBER, most + 1);
    set_item_slot(fields, PENTA_LEVEL, pentagram_level);
    table_set(fields, "temp", int_value(0));
}

void Editor::fresh_spawner(TomlTable &fields) const
{
    const int64_t d = table_int(fields, "driver");

    if (d == driver::SKULL) { /* a template's walls are those of the skull it was made from */
        for (size_t slot = 3; slot < ITEM_SLOTS; slot++) {
            set_item_slot(fields, slot, 0);
        }
    }
    if (d != driver::CRYSTAL) {
        return;
    }
    /* a group of its own: a crystal counts every living character of its group as one it made */
    int64_t most = 0;

    for (const PlacedItem &p : map.items) {
        const int64_t other = table_int(p.table, "driver");

        if (!p.deleted && (other == driver::CRYSTAL || other == driver::SKULL)) {
            most = std::max(most, item_slot(p.table, 0));
        }
    }
    for (const Npc &n : map.npcs) {
        if (!n.deleted) {
            most = std::max(most, table_int(n.table, "group"));
        }
    }
    set_item_slot(fields, 0, most + 1);
}

bool Editor::place_template(int tmpl, int x, int y, int &item, std::string &err)
{
    item = -1;
    if (tmpl < 0 || tmpl >= (int)map.item_templates.size()) {
        err = "no such template";
        return false;
    }
    const ItemTemplate &t = map.item_templates[(size_t)tmpl];

    if (!is_fixture(t)) {
        item = add_item(tmpl, x, y, err);
        return item >= 0;
    }
    if (!MapData::inside(x, y)) {
        err = "off the map";
        return false;
    }
    if (map.item_at(x, y) >= 0) {
        err = "an item stands on this tile";
        return false;
    }
    Tile tile = map.at(x, y);
    const int64_t flags = table_int(t.table, "flags");

    tile.fsprite = (uint16_t)table_first(t.table, "sprite");
    tile.flags |= (flags & IF_MOVEBLOCK ? 1u << 0 : 0u) | (flags & IF_SIGHTBLOCK ? 1u << 1 : 0u);
    current = Step();
    change(x, y, tile);
    commit();
    return true;
}

int Editor::add_item(int tmpl, int x, int y, std::string &err)
{
    current = Step();
    const int made = add_item_in_step(tmpl, x, y, err, nullptr);

    commit();
    return made;
}

int Editor::add_item_in_step(int tmpl, int x, int y, std::string &err, const std::function<void(TomlTable &)> &adjust)
{
    if (tmpl < 0 || tmpl >= (int)map.item_templates.size()) {
        err = "no such template";
        return -1;
    }
    const int number = next_number(map);

    if (number > MAX_ITEM_NUMBER) {
        err = "no item number is free";
        return -1;
    }
    if (!place_ok(-1, x, y, err)) {
        return -1;
    }
    const ItemTemplate &t = map.item_templates[(size_t)tmpl];
    PlacedItem it;

    it.table = t.table;
    table_set(it.table, "temp", int_value(t.number));
    if (table_int(it.table, "driver") == driver::PENTAGRAM) {
        number_pentagram(it.table);
    }
    fresh_spawner(it.table);
    table_set(it.table, "x", int_value(x));
    table_set(it.table, "y", int_value(y));
    if (table_int(it.table, "used") == 0) {
        table_set(it.table, "used", int_value(1));
    }
    if (adjust) {
        adjust(it.table);
    }
    map.item_schema.sort(it.table);
    it.number = number;
    it.sync();
    map.items.push_back(PlacedItem());
    map.items.back().deleted = true;
    map.items.back().number = number;
    change_item((int)map.items.size() - 1, it);
    return (int)map.items.size() - 1;
}

int Editor::add_portal(int ta, int ax, int ay, int tb, int bx, int by, std::string &err)
{
    auto portal_template = [&](int t) {
        if (t < 0 || t >= (int)map.item_templates.size() || map.item_templates[(size_t)t].deleted) {
            err = "no such template";
            return false;
        }
        const TomlTable &tab = map.item_templates[(size_t)t].table;

        if (family_of(tab) != ItemFamily::Portal || !destination_of(tab, 0, 0).editable()) {
            err = "that template is not a portal whose destination can be set";
            return false;
        }
        return true;
    };
    const bool two_way = tb >= 0;
    int lx = bx, ly = by, mx = ax, my = ay; /* where each leads */

    if (!portal_template(ta) || (two_way && !portal_template(tb)) || !place_ok(-1, ax, ay, err)) {
        return -1;
    }
    if (two_way) {
        if ((ax == bx && ay == by) || !place_ok(-1, bx, by, err)) {
            err = ax == bx && ay == by ? "the two ends need two tiles" : err;
            return -1;
        }
        const std::vector<std::pair<int, int>> taken = {{ax, ay}, {bx, by}};

        if (!landing_next_to(map, bx, by, lx, ly, taken) || !landing_next_to(map, ax, ay, mx, my, taken)) {
            err = "no free tile next to one of the ends for the other to lead to";
            return -1;
        }
    } else if (!MapData::inside(bx, by) || (bx == 0 && by == 0)) {
        err = "that tile is not on the map";
        return -1;
    }
    current = Step();
    const int first = add_item_in_step(ta, ax, ay, err, [&](TomlTable &t) { set_destination(t, ax, ay, lx, ly); });

    if (first >= 0 && two_way &&
        add_item_in_step(tb, bx, by, err, [&](TomlTable &t) { set_destination(t, bx, by, mx, my); }) < 0) {
        commit(); /* the second could not be made (no item number is free): take the first back out */
        undo();
        redo_stack.clear();
        return -1;
    }
    commit();
    return first;
}

int Editor::add_item_template(const TomlTable &fields, std::string &err)
{
    current = Step();
    const int made = add_item_template_in_step(fields, err);

    commit();
    return made;
}

int Editor::add_item_template_in_step(const TomlTable &fields, std::string &err)
{
    int top = 0;

    for (const ItemTemplate &t : map.item_templates) {
        top = std::max(top, t.number);
    }
    if (top + 1 >= MAX_ITEM_TEMPLATES) {
        err = "no template number is free";
        return -1;
    }
    ItemTemplate t;

    t.number = top + 1;
    t.table = fields;
    table_set(t.table, "used", int_value(1));
    std::erase_if(t.table, [](const auto &kv) { return kv.first == "x" || kv.first == "y" || kv.first == "temp"; });
    map.item_schema.sort(t.table);
    t.name = table_string(t.table, "name");
    map.item_templates.push_back(ItemTemplate());
    map.item_templates.back().deleted = true; /* the placeholder: undo returns to it */
    map.item_templates.back().number = t.number;
    change_template((int)map.item_templates.size() - 1, t);
    return (int)map.item_templates.size() - 1;
}

bool Editor::replace_item_template(int index, const TomlTable &fields, std::string &err)
{
    ItemTemplate t = map.item_templates[(size_t)index];

    if (t.deleted) {
        err = "the template was removed";
        return false;
    }
    if (table_int(fields, "used") == 0) {
        err = "used must not be 0";
        return false;
    }
    t.table = fields;
    map.item_schema.sort(t.table);
    t.name = table_string(t.table, "name");
    RecordFile now_rec, new_rec;

    now_rec.table = map.item_templates[(size_t)index].table;
    new_rec.table = t.table;
    if (record_text(now_rec) == record_text(new_rec)) {
        return true;
    }
    current = Step();
    change_template(index, t);
    commit();
    return true;
}

bool Editor::replace_item(int index, const TomlTable &fields, std::string &err)
{
    PlacedItem it = map.items[(size_t)index];

    if (it.deleted) {
        err = "the item was deleted";
        return false;
    }
    if (table_int(fields, "used") == 0) {
        err = "used must not be 0 (delete the item instead)";
        return false;
    }
    it.table = fields;
    map.item_schema.sort(it.table);
    it.sync();
    if (!place_ok(index, it.x, it.y, err)) {
        return false;
    }
    RecordFile now_rec, new_rec;

    now_rec.table = map.items[(size_t)index].table;
    new_rec.table = it.table;
    if (record_text(now_rec) == record_text(new_rec)) { /* nothing but zero fields differ */
        return true;
    }
    current = Step();
    change_item(index, it);
    commit();
    return true;
}

int Editor::set_item_slots(const std::set<int> &items, size_t slot, int64_t value)
{
    int n = 0;

    current = Step();
    for (int i : items) {
        if (i < 0 || i >= (int)map.items.size() || map.items[(size_t)i].deleted ||
            item_slot(map.items[(size_t)i].table, slot) == value) {
            continue;
        }
        PlacedItem it = map.items[(size_t)i];

        set_item_slot(it.table, slot, value);
        map.item_schema.sort(it.table);
        it.sync();
        change_item(i, it);
        n++;
    }
    commit();
    return n;
}

bool Editor::save(const std::string &dir, std::string &err, int &written)
{
    namespace fs = std::filesystem;
    std::vector<FileOp> ops;
    std::vector<std::function<void()>> after; /* what changes in the editor once the files are down */
    int count = 0;
    const fs::path root(dir);
    auto write = [&](const fs::path &path, std::string text) {
        ops.push_back({path, false, std::move(text)});
    };
    auto remove = [&](const fs::path &path) {
        ops.push_back({path, true, ""});
    };

    written = 0;
    if (areas_dirty) {
        write(root / "areas.toml", areas_toml(map.areas));
        after.push_back([this]() {
            areas_dirty = false;
            map.areas_from_file = true;
        });
        count++;
    }
    if (recipes_changed()) { /* the books that differ, and the soulstone's list */
        TemplateNames names(map);
        const RecipeTemplates temps = names.templates();
        Recipes now = map.recipes, was = recipes_saved;
        const std::vector<Recipes::Named> bn = now.books(), bw = was.books();

        for (size_t i = 0; i < bn.size(); i++) {
            if (!(*bn[i].book == *bw[i].book)) {
                write(root / "recipes" / (std::string(bn[i].name) + ".toml"),
                      book_toml(bn[i].name, *bn[i].book, temps));
                count++;
            }
        }
        if (now.soulstone_equipment != was.soulstone_equipment) {
            write(root / "recipes" / (std::string(SOULSTONE_FILE) + ".toml"),
                  soulstone_toml(now.soulstone_equipment, temps));
            count++;
        }
        after.push_back([this]() { recipes_saved = map.recipes; });
    }
    if (zones_changed()) { /* a zone that went or was renamed loses its old file; the others are written */
        const fs::path zones = root / "zones";

        for (const auto &kv : zones_saved) {
            const auto now = map.zones.find(kv.first);

            if (now == map.zones.end() || zone_file_name(now->second) != zone_file_name(kv.second)) {
                remove(zones / zone_file_name(kv.second));
                count += now == map.zones.end();
            }
        }
        for (const auto &kv : map.zones) {
            const auto was = zones_saved.find(kv.first);

            if (was == zones_saved.end() || !(was->second == kv.second)) {
                write(zones / zone_file_name(kv.second), zone_toml(kv.second));
                count++;
            }
        }
        after.push_back([this]() { zones_saved = map.zones; });
    }
    for (int c = 0; c < CHUNKS * CHUNKS; c++) {
        if (!dirty_chunk[(size_t)c]) {
            continue;
        }
        bool empty;
        const fs::path path = root / "map" / chunk_file_name(c % CHUNKS, c / CHUNKS);
        const std::string text = chunk_text(map, c % CHUNKS, c / CHUNKS, empty);

        if (empty) {
            remove(path);
        } else {
            write(path, text);
        }
        after.push_back([this, c]() {
            dirty_chunk[(size_t)c] = false;
            dirty_count--;
        });
        count++;
    }
    const fs::path items = root / "items";

    for (int index : dirty_items) {
        PlacedItem &it = map.items[(size_t)index];

        if (it.deleted) {
            if (!it.file.empty()) {
                remove(items / it.file);
            }
            after.push_back([&it]() { it.file.clear(); });
        } else {
            char name[64];
            RecordFile rec;

            snprintf(name, sizeof(name), "%06d-", it.number);
            const std::string file = std::string(name) + record_slug(it.name) + ".toml";

            rec.comment =
                    "# item " + std::to_string(it.number) + " at " + std::to_string(it.x) + "," + std::to_string(it.y);
            rec.table = it.table;
            write(items / file, record_text(rec));
            if (!it.file.empty() && it.file != file) {
                remove(items / it.file);
            }
            after.push_back([&it, file]() { it.file = file; });
        }
        count++;
    }
    const fs::path templates = root / "item_templates";

    for (int index : dirty_templates) {
        ItemTemplate &t = map.item_templates[(size_t)index];

        if (t.deleted) {
            if (!t.file.empty()) {
                remove(templates / t.file);
            }
            after.push_back([&t]() { t.file.clear(); });
        } else {
            char name[64];
            RecordFile rec;

            snprintf(name, sizeof(name), "%04d-", t.number);
            const std::string file = std::string(name) + record_slug(t.name) + ".toml";

            rec.comment = "# item template " + std::to_string(t.number);
            rec.table = t.table;
            write(templates / file, record_text(rec));
            if (!t.file.empty() && t.file != file) {
                remove(templates / t.file);
            }
            after.push_back([&t, file]() { t.file = file; });
        }
        count++;
    }
    const fs::path npcs = root / "char_templates";

    for (int index : dirty_npcs) {
        Npc &n = map.npcs[(size_t)index];

        if (n.deleted) {
            if (!n.file.empty()) {
                remove(npcs / n.file);
            }
            after.push_back([&n]() { n.file.clear(); });
        } else {
            char name[64];
            RecordFile rec;

            snprintf(name, sizeof(name), "%04d-", n.number);
            const std::string file = std::string(name) + record_slug(n.name) + ".toml";

            rec.comment = n.comment;
            rec.table = n.table;
            write(npcs / file, record_text(rec));
            if (!n.file.empty() && n.file != file) {
                remove(npcs / n.file);
            }
            after.push_back([&n, file]() { n.file = file; });
        }
        count++;
    }
    if (!apply_file_ops(root, ops, err)) {
        return false; /* nothing was changed on disk, and everything stays unsaved */
    }
    for (const auto &f : after) {
        f();
    }
    dirty_items.clear();
    dirty_npcs.clear();
    dirty_templates.clear();
    written = count;
    return true;
}

void Editor::reset()
{
    usage.clear();
    std::fill(dirty_chunk.begin(), dirty_chunk.end(), false);
    dirty_count = 0;
    dirty_items.clear();
    dirty_npcs.clear();
    dirty_templates.clear();
    areas_dirty = false;
    recipes_saved = map.recipes;
    zones_saved = map.zones;
    undo_stack.clear();
    redo_stack.clear();
    current = Step();
    changed.clear();
    in_stroke = false;
}

std::vector<int> Editor::take_changed()
{
    std::vector<int> out;

    out.swap(changed);
    return out;
}
