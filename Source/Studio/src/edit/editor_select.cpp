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
#include <deque>

namespace {

bool passes(const Tile &t, const SelectMask &mask)
{
    return !mask.flags || (t.flags & mask.flags) != 0;
}

/* whether the tile itself is taken: with only fsprite or decoration checked, a tile joins only when it has one */
bool takes_tile(const Tile &t, const SelectMask &mask)
{
    if (!mask.tiles) {
        return false;
    }
    if ((mask.parts & PART_FLOOR) || !(mask.parts & (PART_FSPRITE | PART_DECOR))) {
        return true;
    }
    return ((mask.parts & PART_FSPRITE) && t.fsprite) || ((mask.parts & PART_DECOR) && t.decor);
}

} // namespace

Selection Editor::select_rect(int x0, int y0, int x1, int y1, const SelectMask &mask) const
{
    Selection s;

    x0 = std::clamp(x0, 0, MAP_SIZE - 1);
    x1 = std::clamp(x1, 0, MAP_SIZE - 1);
    y0 = std::clamp(y0, 0, MAP_SIZE - 1);
    y1 = std::clamp(y1, 0, MAP_SIZE - 1);
    for (int y = std::min(y0, y1); y <= std::max(y0, y1); y++) {
        for (int x = std::min(x0, x1); x <= std::max(x0, x1); x++) {
            if (!passes(map.at(x, y), mask)) {
                continue;
            }
            if (takes_tile(map.at(x, y), mask)) {
                s.tiles.insert(y * MAP_SIZE + x);
            }
            for (int i = map.item_at(x, y); mask.items && i >= 0; i = map.items[(size_t)i].next) {
                if (mask.takes_item(map.items[(size_t)i].table)) {
                    s.items.insert(i);
                }
            }
            const int n = map.npc_at[(size_t)x + (size_t)y * MAP_SIZE];

            if (mask.npcs && n >= 0) {
                s.npcs.insert(n);
            }
        }
    }
    return s;
}

Selection Editor::select_sprite(int nr, Layer layer, const SelectMask &mask) const
{
    Selection s;

    if (nr <= 0 || (layer != Layer::Floor && layer != Layer::Fsprite && layer != Layer::Decor)) {
        return s;
    }
    for (int y = 0; y < MAP_SIZE; y++) {
        for (int x = 0; x < MAP_SIZE; x++) {
            const Tile &t = map.at(x, y);

            if ((layer == Layer::Floor     ? t.sprite
                 : layer == Layer::Fsprite ? t.fsprite
                                           : t.decor) == nr &&
                passes(t, mask)) {
                s.tiles.insert(y * MAP_SIZE + x);
            }
        }
    }
    return s;
}

int Editor::replace_sprite(Layer layer, int from, int to)
{
    SelectMask tiles_only;

    tiles_only.items = tiles_only.npcs = false;
    if (from == to) {
        return 0;
    }
    const Selection with = select_sprite(from, layer, tiles_only);

    if (layer != Layer::Decor) {
        return set_layer(with, layer, to);
    }
    int n = 0;

    history.begin();
    for (int i : with.tiles) {
        Tile t = map.tiles[(size_t)i];

        put_decor(t, to, t.decor_x, t.decor_y);
        n += history.change_tile(i % MAP_SIZE, i / MAP_SIZE, t);
    }
    history.commit();
    return n;
}

Selection Editor::select_at(int x, int y, const SelectMask &mask) const
{
    Selection s;

    if (!MapData::inside(x, y) || !passes(map.at(x, y), mask)) {
        return s;
    }
    if (takes_tile(map.at(x, y), mask)) {
        s.tiles.insert(y * MAP_SIZE + x);
    }
    if (map.item_at(x, y) >= 0 && mask.takes_item(map.items[(size_t)map.item_at(x, y)].table)) {
        s.items.insert(map.item_at(x, y));
    }
    const int n = map.npc_at[(size_t)x + (size_t)y * MAP_SIZE];

    if (mask.npcs && n >= 0) {
        s.npcs.insert(n);
    }
    return s;
}

Selection Editor::select_connected(int x, int y, const SelectMask &mask) const
{
    Selection s;

    if (!MapData::inside(x, y)) {
        return s;
    }
    const Tile start = map.at(x, y);

    if (mask.flags && !(start.flags & mask.flags)) {
        return s; /* the filter wants tiles that carry its flags */
    }
    auto same = [&](const Tile &t) {
        return mask.flags ? (t.flags & mask.flags) == (start.flags & mask.flags)
                          : t.sprite == start.sprite && t.fsprite == start.fsprite;
    };
    std::deque<int> todo{y * MAP_SIZE + x};
    std::set<int> seen{y * MAP_SIZE + x};
    SelectMask each = mask;

    each.flags = 0; /* the filter picked the region; everything on its tiles goes along */
    while (!todo.empty() && (int)seen.size() <= FILL_LIMIT) {
        const int i = todo.front();

        todo.pop_front();
        const Selection one = select_at(i % MAP_SIZE, i / MAP_SIZE, each);

        s.tiles.insert(one.tiles.begin(), one.tiles.end());
        s.items.insert(one.items.begin(), one.items.end());
        s.npcs.insert(one.npcs.begin(), one.npcs.end());
        for (const int d : {1, -1, MAP_SIZE, -MAP_SIZE}) {
            const int j = i + d;

            if (j < 0 || j >= MAP_SIZE * MAP_SIZE || (d == 1 && j % MAP_SIZE == 0) ||
                (d == -1 && j % MAP_SIZE == MAP_SIZE - 1) || seen.count(j) || !same(map.tiles[(size_t)j])) {
                continue;
            }
            seen.insert(j);
            todo.push_back(j);
        }
    }
    return s;
}

void Editor::combine(Selection &into, const Selection &other, SelectMode mode)
{
    if (mode == SelectMode::Replace) {
        into = other;
        return;
    }
    auto merge = [&](std::set<int> &a, const std::set<int> &b) {
        for (int v : b) {
            if (mode == SelectMode::Remove) {
                a.erase(v);
            } else {
                a.insert(v);
            }
        }
    };

    merge(into.tiles, other.tiles);
    merge(into.items, other.items);
    merge(into.npcs, other.npcs);
}

int Editor::edit_flags(const Selection &sel, uint32_t bits, FlagAction action)
{
    int n = 0;

    history.begin();
    for (int i : sel.tiles) {
        Tile t = map.tiles[(size_t)i];

        t.flags = action == FlagAction::Set     ? t.flags | bits
                  : action == FlagAction::Clear ? t.flags & ~bits
                                                : t.flags ^ bits;
        n += history.change_tile(i % MAP_SIZE, i / MAP_SIZE, t);
    }
    history.commit();
    return n;
}

int Editor::set_layer(const Selection &sel, Layer layer, int value)
{
    int n = 0;

    if (!sprite_fits(layer, value)) {
        return 0;
    }
    learn_table(layer, value);
    history.begin();
    for (int i : sel.tiles) {
        Tile t = map.tiles[(size_t)i];

        switch (layer) {
        case Layer::Floor:
            t.sprite = (uint16_t)value;
            break;
        case Layer::Fsprite:
            put_foreground(t, value);
            break;
        case Layer::Decor:
            put_decor(t, value, brush.right, brush.down);
            break;
        case Layer::Zone:
            t.zone = (uint16_t)value;
            break;
        case Layer::Flags:
            t.flags = (uint32_t)value;
            break;
        }
        n += history.change_tile(i % MAP_SIZE, i / MAP_SIZE, t);
    }
    history.commit();
    return n;
}

int Editor::delete_selected_items(const Selection &sel)
{
    int n = 0;

    history.begin();
    for (int i : sel.items) {
        if (i < (int)map.items.size() && !map.items[(size_t)i].deleted) {
            PlacedItem gone = map.items[(size_t)i];

            gone.deleted = true;
            history.change_item(i, gone);
            n++;
        }
    }
    history.commit();
    return n;
}

int Editor::take_off_selected_npcs(const Selection &sel)
{
    int n = 0;

    history.begin();
    for (int i : sel.npcs) {
        if (i < (int)map.npcs.size() && map.npcs[(size_t)i].on_map()) {
            Npc off = map.npcs[(size_t)i];

            place_npc(off, 0, 0);
            history.change_npc(i, off);
            n++;
        }
    }
    history.commit();
    return n;
}
