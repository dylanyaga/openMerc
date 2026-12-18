/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* What the Poles and Shrines workflows make: an experience pole, a shrine of Kwai with its room, and a free bit for
   one that shares its bit. Each is one undo step. */
#include "edit/editor.h"

#include "world/loot.h"
#include "world/poles.h"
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

int Editor::add_pole(int x, int y, int64_t exp, std::string &err)
{
    const int base = template_with_driver(map, driver::EXPLORERPOINT);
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
    if (!place_ok(-1, x, y, err)) {
        return -1;
    }
    TomlTable fields = map.item_templates[(size_t)base].table;

    set_pole_bit(fields, bit);
    set_item_slot(fields, POLE_EXP, exp);
    table_set(fields, "name", string_value(pole_name(bit)));
    current = Step();
    const int tmpl = add_item_template_in_step(fields, err);
    const int made = tmpl < 0 ? -1 : add_item_in_step(tmpl, x, y, err, nullptr);

    if (made < 0) {
        commit();
        undo();
        redo_stack.clear();
        return -1;
    }
    commit();
    return made;
}

int Editor::add_shrine(Facing facing, int x, int y, const std::string &name, std::string &err)
{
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
    const int base = template_with_driver(map, driver::SEYANSHRINE);
    const int door = template_index(map, SHRINE_DOOR_TEMPLATE), candle = template_index(map, SHRINE_CANDLE_TEMPLATE);

    if (base < 0 || door < 0 || candle < 0) {
        err = "the content has no shrine, door or candle template to copy";
        return -1;
    }
    TomlTable fields = map.item_templates[(size_t)base].table;

    set_shrine_bit(fields, bit);
    table_set(fields, "name", string_value(name));
    current = Step();
    for (const ShrineTile &t : stamp.tiles) {
        Tile now = map.at(x + t.dx, y + t.dy);

        if (t.sprite) {
            now.sprite = (uint16_t)t.sprite;
        }
        now.fsprite = (uint16_t)t.fsprite;
        now.flags = (now.flags & ~t.clear) | t.set;
        change(x + t.dx, y + t.dy, now);
    }
    const int tmpl = add_item_template_in_step(fields, err);
    int shrine = -1;
    bool ok = tmpl >= 0;

    for (const ShrineItem &i : stamp.items) {
        if (!ok) {
            break;
        }
        const int use = i.role == ShrineItem::Role::Shrine ? tmpl : i.role == ShrineItem::Role::Door ? door : candle;
        const int made = add_item_in_step(use, x + i.dx, y + i.dy, err, nullptr);

        ok = made >= 0;
        if (ok && i.role == ShrineItem::Role::Shrine) {
            shrine = made;
        }
    }
    if (!ok) {
        commit();
        undo();
        redo_stack.clear();
        return -1;
    }
    commit();
    return shrine;
}

bool Editor::give_free_bit(int item, std::string &err)
{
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
    current = Step();
    const int tmpl = add_item_template_in_step(it.table, err); /* the template drops x, y and temp */

    if (tmpl < 0) {
        commit();
        return false;
    }
    table_set(it.table, "temp", int_value(map.item_templates[(size_t)tmpl].number));
    map.item_schema.sort(it.table);
    it.sync();
    change_item(item, it);
    commit();
    return true;
}
