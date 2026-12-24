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
#include <functional>
#include "Common/flags.h"
#include "world/ground.h"
#include "Common/placed_item.h"
#include "Common/placed_npc.h"
#include "Common/recipe_text.h"
#include "Common/zone_text.h"
#include "world/item_family.h"
#include "world/kind_draft.h"
#include "world/loot.h"
#include "world/mine_walls.h"
#include "world/portals.h"
#include "world/record_file.h"
#include "world/template_filter.h"
#include "world/template_names.h"

namespace {

int index_of(int x, int y)
{
    return x + y * MAP_SIZE;
}

/* the item with everything but its own values taken from this kind */
bool take_from_kind(PlacedItem &it, const TomlTable &kind, std::string &err)
{
    TomlTable whole;

    if (!resolve_placed(placed_table(it.table, it.own), kind, whole, it.own, err)) {
        return false;
    }
    it.table = std::move(whole);
    it.sync();
    return true;
}

/* the same for a placed NPC */
bool take_from_kind(Npc &n, const TomlTable &kind, std::string &err)
{
    TomlTable whole;

    if (!resolve_placed_npc(placed_npc_table(n.table, n.own), kind, whole, n.own, err)) {
        return false;
    }
    n.table = std::move(whole);
    n.sync();
    return true;
}

/* a kind's fields from those of an NPC: without the place, and it does not respawn */
TomlTable npc_kind_fields(const TomlTable &fields)
{
    TomlTable out = fields;

    std::erase_if(out, [](const auto &kv) { return npc_place_field(kv.first); });
    table_set(out, "flags", int_value(table_int(out, "flags") & ~(int64_t)CF_RESPAWN));
    return out;
}

} // namespace

void Brush::use_layer(Layer to)
{
    if ((to != Layer::Floor && to != Layer::Fsprite && to != Layer::Decor) || to == remembered) {
        return;
    }
    memory[(int)remembered - (int)Layer::Floor] = sprite;
    sprite = memory[(int)to - (int)Layer::Floor];
    remembered = to;
}

void Editor::paint_tile(int x, int y)
{
    if (!MapData::inside(x, y)) {
        return;
    }
    Tile t = map.at(x, y);
    const int chosen = brush.sprite;

    if ((brush.layer == Layer::Floor || brush.layer == Layer::Fsprite) && !brush.paints_object() &&
        !sprite_fits(brush.layer, chosen)) {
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
        put_foreground(t, chosen);
        t.flags |= brush.paints_object() ? brush.object_flags : 0;
        break;
    case Layer::Decor:
        put_decor(t, chosen, brush.right, brush.down);
        break;
    case Layer::Zone:
        t.zone = (uint16_t)brush.zone;
        break;
    }
    history.change_tile(x, y, t);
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

void Editor::begin_stroke()
{
    learn_table(brush.layer, brush.sprite);
    stroke = history.begin();
    last_x = last_y = -1;
}

void Editor::stroke_to(int x, int y)
{
    if (!stroking() || !MapData::inside(x, y)) {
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
    if (stroking()) {
        history.commit();
    }
}

void Editor::cancel_stroke()
{
    if (stroking()) {
        history.roll_back();
    }
}

void Editor::paint_rect(int x0, int y0, int x1, int y1)
{
    learn_table(brush.layer, brush.sprite);
    history.begin();
    for (int y = std::max(std::min(y0, y1), 0); y <= std::min(std::max(y0, y1), MAP_SIZE - 1); y++) {
        for (int x = std::max(std::min(x0, x1), 0); x <= std::min(std::max(x0, x1), MAP_SIZE - 1); x++) {
            paint_tile(x, y);
        }
    }
    history.commit();
}

bool Editor::fill(int x, int y, std::string &err)
{
    if (!MapData::inside(x, y)) {
        return true;
    }
    if (brush.layer == Layer::Decor) {
        err = "decorations are not flooded: use the pencil, or the rectangle for a row of them";
        return false;
    }
    learn_table(brush.layer, brush.sprite);
    auto key = [&](const Tile &t) -> uint32_t {
        switch (brush.layer) {
        case Layer::Flags:
            return t.flags >> brush.flag_bit & 1;
        case Layer::Floor:
            return t.sprite;
        case Layer::Fsprite:
            return t.fsprite;
        case Layer::Decor:
            return t.decor;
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
    history.begin();
    for (int i : region) {
        paint_tile(i % MAP_SIZE, i / MAP_SIZE);
    }
    history.commit();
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
        brush.use_sprite(t.fsprite);
        break;
    case Layer::Decor:
        brush.sprite = t.decor;
        if (t.decor) {
            brush.right = t.decor_x;
            brush.down = t.decor_y;
        }
        break;
    case Layer::Zone:
        brush.zone = t.zone;
        break;
    }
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
    history.begin();
    history.set_recipes(after);
    history.commit();
    return true;
}

void Editor::put_quest(const Quest &q)
{
    std::map<int, Quest> all = map.quests;

    all[q.number] = q;
    history.begin();
    history.set_quests(std::move(all));
    history.commit();
}

void Editor::delete_quest(int number)
{
    std::map<int, Quest> all = map.quests;

    all.erase(number);
    history.begin();
    history.set_quests(std::move(all));
    history.commit();
}

void Editor::put_knowledge(const Knowledge &after)
{
    history.begin();
    history.set_knowledge(after);
    history.commit();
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
    std::map<int, Zone> zones = map.zones;

    zones[id] = again;
    history.begin();
    history.set_zones(std::move(zones));
    history.commit();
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
    std::map<int, Zone> zones = map.zones;

    zones.erase(id);
    history.begin();
    history.set_zones(std::move(zones));
    history.commit();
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
    history.begin();
    history.set_areas(std::move(after));
    history.commit();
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
    if (n.kind()) {
        n.deleted = x == 0 && y == 0;
        if (n.deleted) {
            return; /* the kind stays; the place too, for undo and paste */
        }
    }
    /* it goes back to where it stands, unless it was told another place */
    if (table_int(n.table, "npc_rest_pos") == index_of(n.x, n.y)) {
        table_set(n.table, "npc_rest_pos", int_value(index_of(x, y)));
    }
    table_set(n.table, "x", int_value(x));
    table_set(n.table, "y", int_value(y));
    /* the server respawns a character at its template's place: on the map it does, off the map it must not */
    const int64_t flags = n.flags();

    table_set(n.table, "flags", int_value(x > 0 ? flags | (int64_t)CF_RESPAWN : flags & ~(int64_t)CF_RESPAWN));
    map.npc_schema.sort(n.table);
    n.sync();
}

bool Editor::move_npc(int index, int x, int y, std::string &err)
{
    Npc n = map.npcs[(size_t)index];

    if ((n.x == x && n.y == y && n.on_map()) || (x == 0 && y == 0 && !n.on_map() && (n.x == 0 || n.deleted))) {
        return true;
    }
    if (!can_place_npc(index, x, y, err)) {
        return false;
    }
    place_npc(n, x, y);
    history.begin();
    history.change_npc(index, n);
    history.commit();
    return true;
}

bool Editor::npc_changes(int index, TomlTable fields, std::map<int, Npc> &changed, std::string &err) const
{
    const auto now = [&](int i) -> const Npc & {
        const auto at = changed.find(i);

        return at == changed.end() ? map.npcs[(size_t)i] : at->second;
    };
    const Npc was = now(index);
    const int kind = was.kind(), k = kind ? map.npc_index(kind) : -1;
    Npc n = was;

    if (was.deleted) {
        err = "the NPC was removed";
        return false;
    }
    if (kind && k < 0) {
        err = "there is no kind " + std::to_string(kind);
        return false;
    }
    map.npc_schema.sort(fields);
    n.table = std::move(fields);
    table_set(n.table, "temp", int_value(kind)); /* a field like any other, but not to be changed here */
    n.sync();
    if (!can_place_npc(index, n.x, n.y, err)) {
        return false;
    }
    Npc top = kind ? now(k) : n; /* the character template that changes */

    if (kind && n.x == 0) {
        err = "a placed NPC must stand on the map";
        return false;
    }
    if (kind && map.placed_npcs_of(kind).size() == 1) { /* the kind gets all that is not the NPC's own already */
        const TomlTable own = placed_npc_table(top.table, was.own);
        TomlTable all = npc_kind_fields(n.table);

        for (const OwnField &f : NPC_OWN_FIELDS) {
            if (was.own & f.bit) {
                const TomlValue *v = toml_find(own, f.column);

                table_set(all, f.column, v ? *v : map.npc_schema.zero_for(f.column));
            }
        }
        map.npc_schema.sort(all);
        top.table = std::move(all);
        top.sync();
    } else if (kind) {
        if (const std::string key = npc_kinds_difference(was.table, n.table); !key.empty()) {
            err = key + " comes from the kind: change it there, or make this a kind of its own";
            return false;
        }
        n.own |= npc_own_differences(was.table, n.table);
    }
    if (kind) {
        if (!take_from_kind(n, top.table, err)) {
            return false;
        }
        map.npc_schema.sort(n.table);
        changed[index] = n;
        if (!same_record(now(k).table, top.table)) {
            changed[k] = top;
        }
        return true;
    }
    std::map<int, Npc> followers;

    for (const int i : map.placed_npcs_of(n.number)) {
        Npc f = now(i);

        if (!take_from_kind(f, n.table, err)) {
            return false;
        }
        map.npc_schema.sort(f.table);
        followers[i] = std::move(f);
    }
    changed[index] = n;
    for (auto &[i, f] : followers) {
        changed[i] = std::move(f);
    }
    return true;
}

void Editor::change_npcs(const std::map<int, Npc> &changed)
{
    history.begin();
    for (const auto &[i, n] : changed) {
        const Npc &was = map.npcs[(size_t)i];

        if (n.own != was.own || !same_record(was.table, n.table)) {
            history.change_npc(i, n);
        }
    }
    history.commit();
}

bool Editor::replace_npc(int index, const TomlTable &fields, std::string &err)
{
    std::map<int, Npc> changed;

    if (!npc_changes(index, fields, changed, err)) {
        return false;
    }
    change_npcs(changed);
    return true;
}

bool Editor::set_npc_fields(const std::vector<int> &npcs, const TomlTable &set, std::string &err)
{
    std::map<int, Npc> changed;

    for (int index : npcs) {
        if (index < 0 || index >= (int)map.npcs.size() || map.npcs[(size_t)index].deleted) {
            continue;
        }
        const auto at = changed.find(index);
        TomlTable fields = at == changed.end() ? map.npcs[(size_t)index].table : at->second.table;

        for (const auto &kv : set) {
            table_set(fields, kv.first, kv.second);
        }
        if (!npc_changes(index, std::move(fields), changed, err)) {
            return false;
        }
    }
    change_npcs(changed);
    return true;
}

bool Editor::number_npc(Npc &n, std::string &err) const
{
    int top = 0;

    for (const Npc &o : map.npcs) {
        top = std::max(top, o.number);
    }
    if (top + 1 > MAXTCHARS - 1) {
        err = "no number is free for a character";
        return false;
    }
    n.number = top + 1;
    n.file.clear();
    n.deleted = false;
    n.comment = "# character template " + std::to_string(n.number);
    return true;
}

int Editor::new_npc(Npc n, int x, int y, std::string &err)
{
    if (!can_place_npc(-1, x, y, err) || !number_npc(n, err)) {
        return -1;
    }
    if (n.kind()) {
        const int k = map.npc_index(n.kind());

        if (k < 0) {
            err = "there is no kind " + std::to_string(n.kind());
            return -1;
        }
        if (!take_from_kind(n, map.npcs[(size_t)k].table, err)) {
            return -1;
        }
    }
    place_npc(n, x, y);
    return history.add_npc(n);
}

int Editor::add_npc(int source, int x, int y, std::string &err, const TomlTable &own)
{
    if (source < 0 || source >= (int)map.npcs.size() || map.npcs[(size_t)source].deleted) {
        err = "no such kind";
        return -1;
    }
    Npc n = map.npcs[(size_t)source];

    if (!n.kind()) { /* the source is the kind */
        const uint32_t bits = own.empty() ? 0 : npc_own_differences(own, n.table);

        n.table = own;
        table_set(n.table, "temp", int_value(n.number));
        n.own = bits;
    }
    history.begin();
    const int made = new_npc(n, x, y, err);

    history.commit();
    return made;
}

int Editor::new_char_template(const TomlTable &fields, std::string &err)
{
    Npc n;

    if (!number_npc(n, err)) {
        return -1;
    }
    n.table = npc_kind_fields(fields);
    table_set(n.table, "used", int_value(1));
    map.npc_schema.sort(n.table);
    n.sync();
    return history.add_npc(n);
}

int Editor::add_char_template(const TomlTable &fields, std::string &err)
{
    history.begin();
    const int made = new_char_template(fields, err);

    history.commit();
    return made;
}

int Editor::make_own_npc_kind(int index, std::string &err)
{
    Npc n = map.npcs[(size_t)index];

    if (n.deleted || !n.kind()) {
        err = n.deleted ? "the NPC was removed" : "it has no kind";
        return -1;
    }
    history.begin();
    const int made = new_char_template(n.table, err);

    if (made >= 0) {
        table_set(n.table, "temp", int_value(map.npcs[(size_t)made].number));
        n.own = 0;
        history.change_npc(index, n);
    }
    history.commit();
    return made;
}

bool Editor::use_npc_kinds_values(int index, uint32_t values, std::string &err)
{
    Npc n = map.npcs[(size_t)index];
    const int k = n.kind() ? map.npc_index(n.kind()) : -1;

    if (n.deleted || k < 0) {
        err = n.deleted ? "the NPC was removed" : "it has no kind";
        return false;
    }
    if (!(n.own & values)) {
        return true;
    }
    n.own &= ~values;
    if (!take_from_kind(n, map.npcs[(size_t)k].table, err)) {
        return false;
    }
    history.begin();
    history.change_npc(index, n);
    history.commit();
    return true;
}

/* the nearest tile round (x, y) that `fits`, ring by ring up to 4 tiles away */
static bool free_tile_near(int x, int y, const std::function<bool(int, int, std::string &)> &fits, int &tx, int &ty,
                           std::string &err)
{
    for (int r = 1; r <= 4; r++) {
        for (int dy = -r; dy <= r; dy++) {
            for (int dx = -r; dx <= r; dx++) {
                std::string ignored;

                if (std::max(std::abs(dx), std::abs(dy)) == r && MapData::inside(x + dx, y + dy) &&
                    fits(x + dx, y + dy, ignored)) {
                    tx = x + dx;
                    ty = y + dy;
                    return true;
                }
            }
        }
    }
    err = "no free tile within 4 tiles";
    return false;
}

int Editor::duplicate_npc(int index, std::string &err)
{
    const Npc n = map.npcs[(size_t)index];
    int x, y;

    if (!free_tile_near(
                n.x, n.y, [&](int tx, int ty, std::string &why) { return can_place_npc(-1, tx, ty, why); }, x, y,
                err)) {
        return -1;
    }
    return add_npc(index, x, y, err);
}

int Editor::next_item_number() const
{
    int top = map.loose_top;

    for (const PlacedItem &i : map.items) {
        top = std::max(top, i.number);
    }
    return top + 1;
}

bool Editor::can_place(int index, int x, int y, std::string &err) const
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
    if (!can_place(index, x, y, err)) {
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
    history.begin();
    history.change_item(index, it);
    history.commit();
    return true;
}

bool Editor::delete_item(int index)
{
    PlacedItem it = map.items[(size_t)index];

    if (it.deleted) {
        return false;
    }
    it.deleted = true;
    history.begin();
    history.change_item(index, it);
    history.commit();
    return true;
}

int Editor::duplicate_item(int index, std::string &err)
{
    PlacedItem it = map.items[(size_t)index];
    int x, y;

    it.number = next_item_number();
    if (it.number > MAXITEM - 1) {
        err = "no item number is free";
        return -1;
    }
    if (!free_tile_near(
                it.x, it.y, [&](int tx, int ty, std::string &why) { return can_place(-1, tx, ty, why); }, x, y, err)) {
        return -1;
    }
    table_set(it.table, "x", int_value(x));
    table_set(it.table, "y", int_value(y));
    it.sync();
    it.file.clear();
    it.deleted = false;
    history.begin();
    const int made = history.add_item(it);

    history.commit();
    return made;
}

/* a new pentagram: the next number after those on the map and the builder's level; both are its own */
void Editor::number_pentagram(TomlTable &fields) const
{
    int64_t most = 0;

    for (const PlacedItem &p : map.items) {
        if (!p.deleted && table_int(p.table, "driver") == IDR_PENTAGRAM) {
            most = std::max(most, item_slot(p.table, IDD_PENTA_NUMBER));
        }
    }
    set_item_slot(fields, IDD_PENTA_NUMBER, most + 1);
    set_item_slot(fields, IDD_PENTA_LEVEL, pentagram_level);
}

void Editor::fresh_spawner(TomlTable &fields) const
{
    const int64_t d = table_int(fields, "driver");

    if (d == IDR_SKULL) { /* a template's walls are those of the skull it was made from */
        set_mine_walls(fields, {});
    }
    if (d != IDR_CRYSTAL) {
        return;
    }
    /* a group of its own: a crystal counts every living character of its group as one it made */
    int64_t most = 0;

    for (const PlacedItem &p : map.items) {
        const int64_t other = table_int(p.table, "driver");

        if (!p.deleted && (other == IDR_CRYSTAL || other == IDR_SKULL)) {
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

int Editor::add_item(int tmpl, int x, int y, std::string &err, const TomlTable &own)
{
    history.begin();
    const int made = add_item_in_step(tmpl, x, y, err, [&](TomlTable &t) {
        if (!own.empty()) {
            take_own_values(t, own);
        }
    });

    history.commit();
    return made;
}

int Editor::add_item_in_step(int tmpl, int x, int y, std::string &err, const std::function<void(TomlTable &)> &adjust)
{
    if (tmpl < 0 || tmpl >= (int)map.item_templates.size()) {
        err = "no such kind";
        return -1;
    }
    const int number = next_item_number();

    if (number > MAXITEM - 1) {
        err = "no item number is free";
        return -1;
    }
    if (!can_place(-1, x, y, err)) {
        return -1;
    }
    const ItemTemplate &t = map.item_templates[(size_t)tmpl];
    PlacedItem it;

    it.table = t.table;
    table_set(it.table, "temp", int_value(t.number));
    if (table_int(it.table, "driver") == IDR_PENTAGRAM) {
        number_pentagram(it.table);
        it.own = own_slot(IDD_PENTA_NUMBER) | own_slot(IDD_PENTA_LEVEL);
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
    it.own |= own_differences(it.table, t.table);
    it.number = number;
    it.sync();
    return history.add_item(it);
}

int Editor::add_item_template(const TomlTable &fields, std::string &err)
{
    history.begin();
    const int made = add_item_template_in_step(fields, err);

    history.commit();
    return made;
}

int Editor::make_quest_item(int like, std::string &err)
{
    const auto from = std::find_if(map.item_templates.begin(), map.item_templates.end(),
                                   [like](const ItemTemplate &i) { return i.number == like && !i.deleted; });

    if (from == map.item_templates.end()) {
        err = "there is no item " + std::to_string(like);
        return -1;
    }
    const TomlTable old = from->table;
    TomlTable t;

    for (const char *same : {"name", "reference", "description", "sprite", "status", "weight"}) {
        if (const TomlValue *v = table_find(old, same)) {
            table_set(t, same, *v);
        }
    }
    table_set(t, "driver", int_value(IDR_QUESTITEM));
    table_set(t, "flags", int_value(IF_TAKE | IF_LOOK));
    return add_item_template(t, err);
}

int Editor::add_item_template_in_step(const TomlTable &fields, std::string &err)
{
    int top = 0;

    for (const ItemTemplate &t : map.item_templates) {
        top = std::max(top, t.number);
    }
    if (top + 1 >= MAXTITEM) {
        err = "no number is free for a kind";
        return -1;
    }
    ItemTemplate t;

    t.number = top + 1;
    t.table = fields;
    table_set(t.table, "used", int_value(1));
    std::erase_if(t.table, [](const auto &kv) { return kv.first == "x" || kv.first == "y" || kv.first == "temp"; });
    map.item_schema.sort(t.table);
    t.name = table_string(t.table, "name");
    return history.add_template(t);
}

bool Editor::replace_item_template(int index, const TomlTable &fields, std::string &err)
{
    ItemTemplate t = map.item_templates[(size_t)index];

    if (t.deleted) {
        err = "the kind was removed";
        return false;
    }
    if (table_int(fields, "used") == 0) {
        err = "used must not be 0";
        return false;
    }
    t.table = fields;
    map.item_schema.sort(t.table);
    t.name = table_string(t.table, "name");
    if (same_record(map.item_templates[(size_t)index].table, t.table)) {
        return true;
    }
    std::vector<std::pair<int, PlacedItem>> followers;

    for (const int i : map.placed_of(t.number)) {
        followers.emplace_back(i, map.items[(size_t)i]);
        if (!take_from_kind(followers.back().second, t.table, err)) {
            return false;
        }
    }
    history.begin();
    history.change_template(index, t);
    for (const auto &[i, it] : followers) {
        history.change_item(i, it);
    }
    history.commit();
    return true;
}

int Editor::make_own_kind(int item, std::string &err)
{
    PlacedItem it = map.items[(size_t)item];

    if (it.deleted) {
        err = "the item was deleted";
        return -1;
    }
    history.begin();
    const int made = add_item_template_in_step(it.table, err); /* it drops the place and the old kind */

    if (made >= 0) {
        table_set(it.table, "temp", int_value(map.item_templates[(size_t)made].number));
        map.item_schema.sort(it.table);
        it.own = 0;
        it.sync();
        history.change_item(item, it);
    }
    history.commit();
    return made;
}

bool Editor::use_kinds_values(int item, uint32_t values, std::string &err)
{
    PlacedItem it = map.items[(size_t)item];
    const ItemTemplate *kind = item_template_of(map, (int)table_int(it.table, "temp"));

    if (it.deleted || !kind) {
        err = it.deleted ? "the item was deleted" : "it has no kind";
        return false;
    }
    if (!(it.own & values)) {
        return true;
    }
    it.own &= ~values;
    if (!take_from_kind(it, kind->table, err)) {
        return false;
    }
    history.begin();
    history.change_item(item, it);
    history.commit();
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
    const TomlTable was = it.table;

    it.table = fields;
    map.item_schema.sort(it.table);
    if (const int64_t number = table_int(fields, "temp"); number != 0) {
        const ItemTemplate *kind = item_template_of(map, (int)number);

        if (!kind) {
            err = "there is no kind " + std::to_string(number);
            return false;
        }
        if (const std::string key = kinds_difference(was, fields); !key.empty()) {
            err = key + " comes from the kind: change it there, or make this its own kind";
            return false;
        }
        it.own |= own_differences(was, fields);
        if (!take_from_kind(it, kind->table, err)) {
            return false;
        }
    }
    it.sync();
    if (!can_place(index, it.x, it.y, err)) {
        return false;
    }
    if (same_record(was, it.table) && it.own == map.items[(size_t)index].own) { /* nothing but zero fields differ */
        return true;
    }
    history.begin();
    history.change_item(index, it);
    history.commit();
    return true;
}

int Editor::set_item_slots(const std::set<int> &items, size_t slot, int64_t value)
{
    int n = 0;

    history.begin();
    for (int i : items) {
        if (i < 0 || i >= (int)map.items.size() || map.items[(size_t)i].deleted ||
            item_slot(map.items[(size_t)i].table, slot) == value) {
            continue;
        }
        PlacedItem it = map.items[(size_t)i];

        set_item_slot(it.table, slot, value);
        it.own |= own_slot(slot);
        map.item_schema.sort(it.table);
        it.sync();
        history.change_item(i, it);
        n++;
    }
    history.commit();
    return n;
}
