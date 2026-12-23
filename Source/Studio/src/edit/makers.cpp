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

} // namespace

int add_pole(Editor &ed, int x, int y, int64_t exp, std::string &err)
{
    const MapData &map = ed.content();
    const int base = template_with_driver(map, IDR_EXPLORERPOINT);
    const int bit = next_free_pole_bit(map);

    if (base < 0) {
        err = "the content has no pole template to copy";
        return -1;
    }
    if (bit < 0) {
        err = "all 128 pole bits are in use";
        return -1;
    }
    if (exp <= 0) {
        err = "a pole must give some experience";
        return -1;
    }
    if (!ed.can_place(-1, x, y, err)) {
        return -1;
    }
    TomlTable fields = map.item_templates[(size_t)base].table;

    set_pole_bit(fields, bit);
    set_item_slot(fields, POLE_EXP, exp);
    table_set(fields, "name", string_value(pole_name(bit)));
    ed.history.begin();
    const int tmpl = ed.add_item_template_in_step(fields, err);
    const int made = tmpl < 0 ? -1 : ed.add_item_in_step(tmpl, x, y, err);

    if (made < 0) {
        ed.history.roll_back();
        return -1;
    }
    ed.history.commit();
    return made;
}

static void build_room(Editor &ed, const ShrineStamp &stamp, int x, int y)
{
    const MapData &map = ed.content();

    for (const ShrineTile &t : stamp.tiles) {
        Tile now = map.at(x + t.dx, y + t.dy);

        if (t.sprite) {
            now.sprite = (uint16_t)t.sprite;
        }
        now.fsprite = (uint16_t)t.fsprite;
        now.flags = (now.flags & ~t.clear) | t.set;
        ed.history.change_tile(x + t.dx, y + t.dy, now);
    }
}

int add_shrine(Editor &ed, Facing facing, int x, int y, const std::string &name, std::string &err)
{
    const MapData &map = ed.content();
    const ShrineStamp stamp = shrine_stamp(facing);

    err = shrine_blocked(map, stamp, x, y);
    if (!err.empty()) {
        return -1;
    }
    if (name.empty()) {
        err = "the shrine needs a name";
        return -1;
    }
    const int bit = next_free_shrine_bit(map);

    if (bit < 0) {
        err = "all 32 shrine bits are in use";
        return -1;
    }
    const int base = template_with_driver(map, IDR_SEYANSHRINE);
    const int door = template_index(map, SHRINE_DOOR_TEMPLATE), candle = template_index(map, SHRINE_CANDLE_TEMPLATE);

    if (base < 0 || door < 0 || candle < 0) {
        err = "the content has no shrine, door or candle template to copy";
        return -1;
    }
    TomlTable fields = map.item_templates[(size_t)base].table;

    set_shrine_bit(fields, bit);
    table_set(fields, "name", string_value(name));
    ed.history.begin();
    build_room(ed, stamp, x, y);
    const int tmpl = ed.add_item_template_in_step(fields, err);
    int shrine = -1;
    bool ok = tmpl >= 0;

    for (const ShrineItem &i : stamp.items) {
        if (!ok) {
            break;
        }
        const int use = i.role == ShrineItem::Role::Shrine ? tmpl : i.role == ShrineItem::Role::Door ? door : candle;
        const int made = ed.add_item_in_step(use, x + i.dx, y + i.dy, err);

        ok = made >= 0;
        if (ok && i.role == ShrineItem::Role::Shrine) {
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
        err = "no such item";
        return false;
    }
    PlacedItem it = map.items[(size_t)item];
    const ItemFamily family = family_of(it.table);

    if (family != ItemFamily::Pole && family != ItemFamily::Shrine) {
        err = "that is neither a pole nor a shrine";
        return false;
    }
    const int bit = family == ItemFamily::Pole ? next_free_pole_bit(map) : next_free_shrine_bit(map);

    if (bit < 0) {
        err = "every bit is in use";
        return false;
    }
    if (family == ItemFamily::Pole) {
        set_pole_bit(it.table, bit);
        table_set(it.table, "name", string_value(pole_name(bit)));
    } else {
        set_shrine_bit(it.table, bit);
    }
    ed.history.begin();
    const int tmpl = ed.add_item_template_in_step(it.table, err); /* the template drops x, y and temp */

    if (tmpl < 0) {
        ed.history.commit();
        return false;
    }
    table_set(it.table, "temp", int_value(map.item_templates[(size_t)tmpl].number));
    it.own = 0; /* the new template says all of it */
    map.item_schema.sort(it.table);
    it.sync();
    ed.history.change_item(item, it);
    ed.history.commit();
    return true;
}

bool rebuild_shrine_room(Editor &ed, int item, Facing facing, std::string &err)
{
    const MapData &map = ed.content();

    if (item < 0 || item >= (int)map.items.size() || map.items[(size_t)item].deleted ||
        family_of(map.items[(size_t)item].table) != ItemFamily::Shrine) {
        err = "that is not a shrine";
        return false;
    }
    const int x = map.items[(size_t)item].x, y = map.items[(size_t)item].y;
    const ShrineStamp stamp = shrine_stamp(facing);
    const int door = template_index(map, SHRINE_DOOR_TEMPLATE), candle = template_index(map, SHRINE_CANDLE_TEMPLATE);
    std::vector<int> old; /* the doors and candles of the old room: replaced */

    if (door < 0 || candle < 0) {
        err = "the content has no door or candle template to copy";
        return false;
    }
    for (const ShrineTile &t : stamp.tiles) {
        const int tx = x + t.dx, ty = y + t.dy;

        if (!MapData::inside(tx, ty) || (tx == 0 && ty == 0)) {
            err = "the room would leave the map";
            return false;
        }
        if (map.npc_at[(size_t)tx + (size_t)ty * MAP_SIZE] >= 0) {
            err = "a character stands at " + std::to_string(tx) + "," + std::to_string(ty);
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
                err = "an item stands at " + std::to_string(tx) + "," + std::to_string(ty) + ": " +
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
    build_room(ed, stamp, x, y);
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

int add_portal(Editor &ed, int ta, int ax, int ay, int tb, int bx, int by, std::string &err)
{
    const MapData &map = ed.content();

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

    if (!portal_template(ta) || (two_way && !portal_template(tb)) || !ed.can_place(-1, ax, ay, err)) {
        return -1;
    }
    if (two_way) {
        if ((ax == bx && ay == by) || !ed.can_place(-1, bx, by, err)) {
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
    ed.history.begin();
    const int first = ed.add_item_in_step(ta, ax, ay, err, [&](TomlTable &t) { set_destination(t, ax, ay, lx, ly); });

    if (first >= 0 && two_way &&
        ed.add_item_in_step(tb, bx, by, err, [&](TomlTable &t) { set_destination(t, bx, by, mx, my); }) < 0) {
        ed.history.roll_back(); /* the second could not be made (no item number is free): take the first back out */
        return -1;
    }
    ed.history.commit();
    return first;
}
