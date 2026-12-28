/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "edit/makers.h"

#include "Common/pictures.h"
#include "world/kind_draft.h"
#include "world/loot.h"
#include "world/poles.h"
#include "world/portals.h"
#include "world/record_file.h"
#include "world/shrines.h"

namespace {

/* the first live item template with the driver, or -1 */
int template_with_driver(const MapData &map, int driver)
{
    for (size_t i = 0; i < map.item_templates.size(); i++) {
        const ItemTemplate &t = map.item_templates[i];

        if (!t.deleted && table_int(t.table, "driver") == driver) {
            return (int)i;
        }
    }
    return -1;
}

/* the index of the item template with this number, or -1 */
int template_index(const MapData &map, int number)
{
    const ItemTemplate *t = item_template_of(map, number);

    return t ? (int)(t - map.item_templates.data()) : -1;
}

/* how the kind with this index looks on the ground */
int look_of(const MapData &map, int index)
{
    const TomlValue *const v = index < 0 ? nullptr : toml_find(map.item_templates[(size_t)index].table, "sprite");

    return v && !v->array.empty() ? (int)v->array[0].integer : 0;
}

constexpr const char *ROOM_FLOOR = studio_picture("ground/earth");
constexpr const char *ROOM_WALL = studio_picture("scenery/walls/brown_stone");

/* false with err if there are no pictures for the room */
bool can_build(const ShrineLook &look, std::string &err)
{
    if (!look.floor || !look.wall) {
        err = std::string("The room needs the sprites ") + ROOM_FLOOR + " and " + ROOM_WALL + ".";
        return false;
    }
    return true;
}

} // namespace

int pole_sprite(const MapData &map)
{
    return look_of(map, template_with_driver(map, IDR_EXPLORERPOINT));
}

ShrineLook shrine_look(const MapData &map, const NumberedSprites &sprites)
{
    return {.floor = sprites.number_of(ROOM_FLOOR),
            .wall = sprites.number_of(ROOM_WALL),
            .shrine = look_of(map, template_with_driver(map, IDR_SEYANSHRINE)),
            .door = look_of(map, template_index(map, SHRINE_DOOR_TEMPLATE)),
            .candle = look_of(map, template_index(map, SHRINE_CANDLE_TEMPLATE))};
}

int add_pole(Editor &ed, int x, int y, int64_t exp, std::string &err)
{
    const MapData &map = ed.content();
    const int base = template_with_driver(map, IDR_EXPLORERPOINT);
    const int bit = next_free_pole_bit(map);

    if (base < 0) {
        err = "The content has no pole to copy.";
        return -1;
    }
    if (bit < 0) {
        err = "All 128 pole bits are in use.";
        return -1;
    }
    if (exp <= 0) {
        err = "A pole must give some experience.";
        return -1;
    }
    if (!ed.can_place(-1, x, y, err)) {
        return -1;
    }
    ed.history.begin();
    const int made = ed.add_item_in_step(base, x, y, err, [&](TomlTable &pole) {
        set_pole_bit(pole, bit);
        set_item_slot(pole, POLE_EXP, exp);
        table_set(pole, "name", string_value(pole_name(bit)));
    });

    ed.history.commit();
    return made;
}

static void build_room(Editor &ed, const ShrineStamp &stamp, const ShrineLook &look, int x, int y)
{
    const MapData &map = ed.content();

    for (const ShrineTile &t : stamp.tiles) {
        Tile now = map.at(x + t.dx, y + t.dy);

        if (t.floor) {
            now.sprite = look.floor;
        }
        now.fsprite = t.wall ? look.wall : 0;
        now.flags = (now.flags & ~t.clear) | t.set;
        ed.history.change_tile(x + t.dx, y + t.dy, now);
    }
}

int add_shrine(Editor &ed, Facing facing, int x, int y, const std::string &name, std::string &err)
{
    const MapData &map = ed.content();
    const ShrineStamp stamp = shrine_stamp(facing);
    const ShrineLook look = shrine_look(map, *ed.sprites);

    err = shrine_blocked(map, stamp, x, y);
    if (!err.empty() || !can_build(look, err)) {
        return -1;
    }
    if (name.empty()) {
        err = "Enter a name for the shrine.";
        return -1;
    }
    const int bit = next_free_shrine_bit(map);

    if (bit < 0) {
        err = "All 32 shrine bits are in use.";
        return -1;
    }
    const int base = template_with_driver(map, IDR_SEYANSHRINE);
    const int door = template_index(map, SHRINE_DOOR_TEMPLATE), candle = template_index(map, SHRINE_CANDLE_TEMPLATE);

    if (base < 0 || door < 0 || candle < 0) {
        err = "The content has no shrine, door or candle to copy.";
        return -1;
    }
    const auto name_it = [&](TomlTable &shrine) {
        set_shrine_bit(shrine, bit);
        table_set(shrine, "name", string_value(name));
    };

    ed.history.begin();
    build_room(ed, stamp, look, x, y);
    int shrine = -1;
    bool ok = true;

    for (const ShrineItem &i : stamp.items) {
        if (!ok) {
            break;
        }
        const bool itself = i.role == ShrineItem::Role::Shrine;
        const int use = itself ? base : i.role == ShrineItem::Role::Door ? door : candle;
        const int made = ed.add_item_in_step(use, x + i.dx, y + i.dy, err,
                                             itself ? std::function<void(TomlTable &)>(name_it) : nullptr);

        ok = made >= 0;
        if (itself) {
            shrine = made;
        }
    }
    if (!ok) {
        ed.history.roll_back();
        return -1;
    }
    ed.history.commit();
    return shrine;
}

bool give_free_bit(Editor &ed, int item, std::string &err)
{
    const MapData &map = ed.content();

    if (item < 0 || item >= (int)map.items.size() || map.items[(size_t)item].deleted) {
        err = "There is no such item.";
        return false;
    }
    TomlTable fields = map.items[(size_t)item].table;
    const ItemFamily family = family_of(fields);

    if (family != ItemFamily::Pole && family != ItemFamily::Shrine) {
        err = "This is neither a pole nor a shrine.";
        return false;
    }
    const int bit = family == ItemFamily::Pole ? next_free_pole_bit(map) : next_free_shrine_bit(map);

    if (bit < 0) {
        err = "All bits are in use.";
        return false;
    }
    if (family == ItemFamily::Pole) {
        set_pole_bit(fields, bit);
        table_set(fields, "name", string_value(pole_name(bit)));
    } else {
        set_shrine_bit(fields, bit);
    }
    return ed.replace_item(item, fields, err);
}

bool rebuild_shrine_room(Editor &ed, int item, Facing facing, std::string &err)
{
    const MapData &map = ed.content();

    if (item < 0 || item >= (int)map.items.size() || map.items[(size_t)item].deleted ||
        map.items[(size_t)item].family != ItemFamily::Shrine) {
        err = "This is not a shrine.";
        return false;
    }
    const int x = map.items[(size_t)item].x, y = map.items[(size_t)item].y;
    const ShrineStamp stamp = shrine_stamp(facing);
    const ShrineLook look = shrine_look(map, *ed.sprites);
    const int door = template_index(map, SHRINE_DOOR_TEMPLATE), candle = template_index(map, SHRINE_CANDLE_TEMPLATE);
    std::vector<int> old; /* the doors and candles of the old room: replaced */

    if (door < 0 || candle < 0) {
        err = "The content has no door or candle to copy.";
        return false;
    }
    if (!can_build(look, err)) {
        return false;
    }
    for (const ShrineTile &t : stamp.tiles) {
        const int tx = x + t.dx, ty = y + t.dy;

        if (!MapData::inside(tx, ty) || (tx == 0 && ty == 0)) {
            err = "The room would leave the map.";
            return false;
        }
        if (map.npc_at[(size_t)tx + (size_t)ty * MAP_SIZE] >= 0) {
            err = "There is a character at " + std::to_string(tx) + "," + std::to_string(ty);
            return false;
        }
        for (int i = map.item_at(tx, ty); i >= 0; i = map.items[(size_t)i].next) {
            const TomlTable &t2 = map.items[(size_t)i].table;

            if (i == item) {
                continue;
            }
            if (table_int(t2, "driver") == IDR_SEYANDOOR || table_int(t2, "temp") == SHRINE_CANDLE_TEMPLATE) {
                old.push_back(i);
            } else {
                err = "There is an item at " + std::to_string(tx) + "," + std::to_string(ty) + ": " +
                      map.items[(size_t)i].name;
                return false;
            }
        }
    }
    ed.history.begin();
    for (int i : old) {
        PlacedItem gone = map.items[(size_t)i];

        gone.deleted = true;
        ed.history.change_item(i, gone);
    }
    build_room(ed, stamp, look, x, y);
    bool ok = true;

    for (const ShrineItem &i : stamp.items) {
        if (ok && i.role != ShrineItem::Role::Shrine) {
            ok = ed.add_item_in_step(i.role == ShrineItem::Role::Door ? door : candle, x + i.dx, y + i.dy, err) >= 0;
        }
    }
    if (!ok) {
        ed.history.roll_back();
        return false;
    }
    ed.history.commit();
    return true;
}

int add_portal(Editor &ed, int ta, int ax, int ay, int tb, int bx, int by, std::string &err, const TomlTable &own_a,
               const TomlTable &own_b)
{
    const MapData &map = ed.content();

    auto portal_template = [&](int t) {
        if (t < 0 || t >= (int)map.item_templates.size() || map.item_templates[(size_t)t].deleted) {
            err = "There is no such kind.";
            return false;
        }
        const TomlTable &tab = map.item_templates[(size_t)t].table;

        if (family_of(tab) != ItemFamily::Portal || !destination_of(tab, 0, 0).editable()) {
            err = "This kind is not a portal with a destination to set.";
            return false;
        }
        return true;
    };
    const bool two_way = tb >= 0;
    int lx = bx, ly = by, mx = ax, my = ay; /* where each leads */

    if (!portal_template(ta) || (two_way && !portal_template(tb)) || !ed.can_place(-1, ax, ay, err)) {
        return -1;
    }
    if (two_way) {
        if ((ax == bx && ay == by) || !ed.can_place(-1, bx, by, err)) {
            err = ax == bx && ay == by ? "The two ends must be on different tiles." : err;
            return -1;
        }
        const std::vector<std::pair<int, int>> taken = {{ax, ay}, {bx, by}};

        if (!landing_next_to(map, bx, by, lx, ly, taken) || !landing_next_to(map, ax, ay, mx, my, taken)) {
            err = "There is no free tile next to one of the ends for the other to lead to.";
            return -1;
        }
    } else if (!MapData::inside(bx, by) || (bx == 0 && by == 0)) {
        err = "This tile is not on the map.";
        return -1;
    }
    ed.history.begin();
    const int first = ed.add_item_in_step(ta, ax, ay, err, [&](TomlTable &t) {
        if (!own_a.empty()) {
            take_own_values(t, own_a);
        }
        set_destination(t, ax, ay, lx, ly);
    });

    const auto other_end = [&](TomlTable &t) {
        if (!own_b.empty()) {
            take_own_values(t, own_b);
        }
        set_destination(t, bx, by, mx, my);
    };

    if (first >= 0 && two_way && ed.add_item_in_step(tb, bx, by, err, other_end) < 0) {
        ed.history.roll_back(); /* the second could not be made (no item number is free): take the first back out */
        return -1;
    }
    ed.history.commit();
    return first;
}
