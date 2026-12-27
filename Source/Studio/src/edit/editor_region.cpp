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
#include <map>

Tile Editor::with_parts(Tile there, const Tile &from, unsigned parts)
{
    if (parts == PART_ALL) {
        return from;
    }
    if (parts & PART_FLOOR) {
        there.sprite = from.sprite;
    }
    if (parts & PART_FSPRITE) { /* a wall takes its blocking flags along */
        there.fsprite = from.fsprite;
        there.item_x = from.item_x;
        there.item_y = from.item_y;
        there.flags = (there.flags & ~FSPRITE_FLAGS) | (from.flags & FSPRITE_FLAGS);
    }
    if (parts & PART_DECOR) {
        put_decor(there, from.decor, from.decor_x, from.decor_y);
    }
    if (parts & PART_REST) {
        there.flags = (there.flags & FSPRITE_FLAGS) | (from.flags & ~FSPRITE_FLAGS);
        there.zone = from.zone;
    }
    return there;
}

Clip Editor::copy(int x0, int y0, int x1, int y1, const SelectMask &mask) const
{
    Clip c;

    if (x0 > x1) {
        std::swap(x0, x1);
    }
    if (y0 > y1) {
        std::swap(y0, y1);
    }
    x0 = std::max(x0, 0);
    y0 = std::max(y0, 0);
    x1 = std::min(x1, MAP_SIZE - 1);
    y1 = std::min(y1, MAP_SIZE - 1);
    if (x1 < x0 || y1 < y0) {
        return c;
    }
    c.w = x1 - x0 + 1;
    c.h = y1 - y0 + 1;
    c.tiles_layer = mask.tiles;
    c.parts = mask.parts;
    c.items_layer = mask.items;
    for (int y = y0; y <= y1; y++) {
        for (int x = x0; x <= x1; x++) {
            const bool in = !mask.flags || (map.at(x, y).flags & mask.flags) != 0;

            c.tiles.push_back(map.at(x, y));
            c.in.push_back(in);
            if (!in) {
                continue;
            }
            for (int i = map.item_at(x, y); mask.items && i >= 0; i = map.items[(size_t)i].next) {
                c.items.push_back({x - x0, y - y0, map.items[(size_t)i].table, map.items[(size_t)i].own});
            }
            const int n = map.npc_at[(size_t)x + (size_t)y * MAP_SIZE];

            if (mask.npcs && n >= 0) {
                c.npcs.push_back({x - x0, y - y0, n, map.npcs[(size_t)n].table, map.npcs[(size_t)n].own, false});
            }
        }
    }
    return c;
}

void Editor::take_items_off(int x, int y)
{
    for (int i = map.item_at(x, y); i >= 0;) {
        const int next = map.items[(size_t)i].next;
        PlacedItem gone = map.items[(size_t)i];

        gone.deleted = true;
        history.change_item(i, gone);
        i = next;
    }
}

Clip Editor::cut_in_step(int x0, int y0, int x1, int y1, const SelectMask &mask)
{
    Clip c = copy(x0, y0, x1, y1, mask);

    if (c.empty()) {
        return c;
    }
    x0 = std::max(std::min(x0, x1), 0);
    y0 = std::max(std::min(y0, y1), 0);
    for (int y = y0; y < y0 + c.h; y++) {
        for (int x = x0; x < x0 + c.w; x++) {
            if (!c.in[(size_t)(x - x0) + (size_t)(y - y0) * (size_t)c.w]) {
                continue;
            }
            if (c.tiles_layer) {
                history.change_tile(x, y, with_parts(map.at(x, y), Tile(), c.parts)); /* only what moves is taken */
            }
            if (c.items_layer) {
                take_items_off(x, y);
            }
        }
    }
    for (Clip::ClipNpc &n : c.npcs) {
        Npc off = map.npcs[(size_t)n.index];

        place_npc(off, 0, 0);
        history.change_npc(n.index, off);
        n.cut = true;
    }
    return c;
}

Clip Editor::cut(int x0, int y0, int x1, int y1, const SelectMask &mask)
{
    history.begin();
    Clip c = cut_in_step(x0, y0, x1, y1, mask);

    history.commit();
    return c;
}

bool Editor::paste_in_step(const Clip &clip, int x, int y, std::string &err)
{
    if (clip.empty()) {
        err = "There is nothing to paste.";
        return false;
    }
    if (!MapData::inside(x, y)) {
        err = "Click a tile on the map to paste.";
        return false;
    }
    for (int dy = 0; dy < clip.h; dy++) {
        for (int dx = 0; dx < clip.w; dx++) {
            const int tx = x + dx, ty = y + dy;

            if (!MapData::inside(tx, ty) || !clip.in[(size_t)dx + (size_t)dy * (size_t)clip.w]) {
                continue;
            }
            if (clip.tiles_layer) {
                const Tile &from = clip.tiles[(size_t)dx + (size_t)dy * clip.w];

                history.change_tile(tx, ty, with_parts(map.at(tx, ty), from, clip.parts));
            }
            if (clip.items_layer) { /* what stood there is replaced */
                take_items_off(tx, ty);
            }
        }
    }
    int skipped = 0;

    for (const Clip::ClipItem &ci : clip.items) {
        const int tx = x + ci.dx, ty = y + ci.dy;
        PlacedItem it;
        std::string ignored;

        if (!can_place(-1, tx, ty, ignored)) {
            skipped++;
            continue;
        }
        it.table = ci.table;
        it.own = ci.own;
        table_set(it.table, "x", int_value(tx));
        table_set(it.table, "y", int_value(ty));
        it.number = next_item_number();
        if (it.number > MAXITEM - 1) {
            err = "There is no free item number.";
            return false;
        }
        it.sync();
        history.add_item(it);
    }
    for (const Clip::ClipNpc &cn : clip.npcs) {
        const int tx = x + cn.dx, ty = y + cn.dy;
        std::string ignored;

        if (!MapData::inside(tx, ty) || !can_place_npc(cn.cut ? cn.index : -1, tx, ty, ignored)) {
            skipped++;
            continue;
        }
        if (cn.cut && !map.npcs[(size_t)cn.index].on_map()) { /* the same NPC goes back to the map */
            Npc n = map.npcs[(size_t)cn.index];

            place_npc(n, tx, ty);
            history.change_npc(cn.index, n);
        } else { /* a copy: a new NPC made from its record */
            Npc n;

            n.table = cn.table;
            n.own = cn.own;
            n.sync();
            if (new_npc(n, tx, ty, ignored) < 0) {
                err = ignored;
                return false;
            }
        }
    }
    if (skipped) {
        err = "Items or NPCs that did not fit: " + std::to_string(skipped);
    }
    return true;
}

bool Editor::paste(const Clip &clip, int x, int y, std::string &err)
{
    history.begin();
    const bool ok = paste_in_step(clip, x, y, err);

    history.commit();
    return ok;
}

bool Editor::move_region(int x0, int y0, int x1, int y1, int x, int y, std::string &err, const SelectMask &mask)
{
    history.begin();
    const Clip c = cut_in_step(x0, y0, x1, y1, mask);
    const bool ok = paste_in_step(c, x, y, err);

    history.commit();
    return ok;
}

bool Editor::move_selection(const Selection &sel, int dx, int dy, std::string &err, const SelectMask &mask)
{
    if (sel.empty() || (dx == 0 && dy == 0)) {
        return true;
    }
    /* the places that move: the selected tiles (with what the mask takes from them), and the places of selected
       items and NPCs on tiles that are not selected (only that item and that NPC go) */
    struct Place {
        int tile;
        SelectMask mask;
    };
    std::vector<Place> places;

    for (int t : sel.tiles) {
        places.push_back({t, mask});
    }
    std::map<int, SelectMask> alone;

    for (int i : sel.items) {
        const PlacedItem &p = map.items[(size_t)i];
        const int t = p.y * MAP_SIZE + p.x;

        if (!p.deleted && !sel.tiles.count(t)) {
            SelectMask &m = alone[t];

            m.tiles = m.npcs = false;
            m.items = true;
        }
    }
    for (int i : sel.npcs) {
        const Npc &n = map.npcs[(size_t)i];
        const int t = n.y * MAP_SIZE + n.x;

        if (n.on_map() && !sel.tiles.count(t)) {
            auto at = alone.find(t);

            if (at == alone.end()) {
                SelectMask m;

                m.tiles = m.items = false;
                at = alone.emplace(t, m).first;
            }
            at->second.npcs = true;
        }
    }
    for (const auto &a : alone) {
        places.push_back({a.first, a.second});
    }
    for (const Place &pl : places) {
        if (!MapData::inside(pl.tile % MAP_SIZE + dx, pl.tile / MAP_SIZE + dy)) {
            err = "This would move part of it off the map.";
            return false;
        }
    }
    history.begin();
    std::vector<Clip> clips;

    clips.reserve(places.size());
    for (const Place &pl :
         places) { /* everything is lifted before anything is put down: the new place may be an old one */
        clips.push_back(
                cut_in_step(pl.tile % MAP_SIZE, pl.tile / MAP_SIZE, pl.tile % MAP_SIZE, pl.tile / MAP_SIZE, pl.mask));
    }
    bool ok = true;
    size_t i = 0;

    for (const Place &pl : places) {
        const Clip &c = clips[i++];

        if (!c.empty()) {
            ok = paste_in_step(c, pl.tile % MAP_SIZE + dx, pl.tile / MAP_SIZE + dy, err) && ok;
        }
    }
    history.commit();
    return ok;
}
