/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The editor's work on what hangs on walls and lies on tables: decorations and the heights of tables. */
#include "edit/editor.h"

#include <algorithm>
#include "Common/content_text.h"

void Editor::put_decor(Tile &t, int sprite, int right, int down)
{
    t.decor = (uint16_t)sprite;
    t.decor_x = sprite ? (int8_t)std::clamp(right, -MAX_SHIFT, MAX_SHIFT) : (int8_t)0;
    t.decor_y = sprite ? (int8_t)std::clamp(down, -MAX_SHIFT, MAX_SHIFT) : (int8_t)0;
}

void Editor::learn_table(Layer layer, int sprite)
{
    table_look = {};
    if (layer != Layer::Fsprite || sprite <= 0) {
        return;
    }
    for (const Tile &t : map.tiles) {
        if (t.fsprite == sprite && (t.flags & MF_SURFACE)) {
            table_look = {true, t.item_x, t.item_y};
            return;
        }
    }
}

/* another foreground than before: a table is one from the start, and what is no table takes nothing */
void Editor::put_foreground(Tile &t, int sprite) const
{
    if (t.fsprite == sprite) {
        return;
    }
    t.fsprite = (uint16_t)sprite;
    if (table_look.table) {
        t.flags |= MF_SURFACE;
        t.item_x = table_look.right;
        t.item_y = table_look.down;
    } else if (t.flags & MF_SURFACE) {
        t.flags &= ~(uint32_t)MF_SURFACE;
        t.item_x = t.item_y = 0;
    }
}

int Editor::nudge_decor(const std::set<int> &tiles, int right, int down)
{
    int n = 0;

    history.begin();
    for (int i : tiles) {
        Tile t = map.tiles[(size_t)i];

        put_decor(t, t.decor, t.decor_x + right, t.decor_y + down);
        n += history.change_tile(i % MAP_SIZE, i / MAP_SIZE, t);
    }
    history.commit();
    return n;
}

int Editor::place_decor(const std::set<int> &tiles, int right, int down)
{
    int n = 0;

    history.begin();
    for (int i : tiles) {
        Tile t = map.tiles[(size_t)i];

        put_decor(t, t.decor, right, down);
        n += history.change_tile(i % MAP_SIZE, i / MAP_SIZE, t);
    }
    history.commit();
    return n;
}

int Editor::set_table(const std::set<int> &tiles, bool table, int right, int down)
{
    int n = 0;

    history.begin();
    for (int i : tiles) {
        Tile t = map.tiles[(size_t)i];

        t.flags = table ? t.flags | (uint32_t)MF_SURFACE : t.flags & ~(uint32_t)MF_SURFACE;
        t.item_x = (int8_t)std::clamp(right, -MAX_SHIFT, MAX_SHIFT);
        t.item_y = (int8_t)std::clamp(down, -MAX_SHIFT, MAX_SHIFT);
        n += history.change_tile(i % MAP_SIZE, i / MAP_SIZE, t);
    }
    history.commit();
    return n;
}

bool Editor::can_decorate(int item, int dx, int dy, std::string &err) const
{
    const PlacedItem &it = map.items[(size_t)item];
    const uint64_t flags = (uint64_t)table_int(it.table, "flags");
    const TomlValue *light = table_find(it.table, "light");

    if (it.deleted || !it.sprite) {
        err = "there is no picture to hang up";
        return false;
    }
    if (table_int(it.table, "driver") || (flags & (IF_TAKE | IF_USE | IF_USESPECIAL | IF_STEPACTION | IF_HIDDEN)) ||
        (light && !toml_zero(*light))) {
        err = "it does something (it can be taken or used, or gives light): it has to stay an item";
        return false;
    }
    if (!MapData::inside(it.x + dx, it.y + dy)) {
        err = "that would be off the map";
        return false;
    }
    if (map.at(it.x + dx, it.y + dy).decor) {
        err = "that tile has a decoration already";
        return false;
    }
    return true;
}

int Editor::make_decor(int item, int dx, int dy, std::string &err)
{
    if (!can_decorate(item, dx, dy, err)) {
        return -1;
    }
    PlacedItem gone = map.items[(size_t)item];
    const uint64_t flags = (uint64_t)table_int(gone.table, "flags");
    const int x = gone.x + dx, y = gone.y + dy;
    Tile stood = map.at(gone.x, gone.y);
    /* a step in x is 16 pixels right and 8 down on the screen, one in y 16 right and 8 up: taken back, so that the
       picture stays */
    const int right = stood.item_x - 16 * (dx + dy), down = stood.item_y - 8 * (dx - dy);

    history.begin();
    stood.flags |= (uint32_t)((flags & IF_MOVEBLOCK ? MF_MOVEBLOCK : 0) | (flags & IF_SIGHTBLOCK ? MF_SIGHTBLOCK : 0));
    history.change_tile(gone.x, gone.y, stood);
    Tile hung = map.at(x, y);

    put_decor(hung, gone.sprite, right, down);
    history.change_tile(x, y, hung);
    gone.deleted = true;
    history.change_item(item, gone);
    history.commit();
    return x + y * MAP_SIZE;
}
