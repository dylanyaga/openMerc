/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
/* The tools that select tiles, items and NPCs together and move them: see map_tools.h. */
#include "app/map_tools.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include "app/desk.h"

namespace {

/* `shown(x, y, sprite)` for every selected item and NPC that stands on the map */
template <class F> void each_thing(const MapData &map, const Selection &sel, F shown)
{
    for (int i : sel.items) {
        if (i < (int)map.items.size() && !map.items[(size_t)i].deleted) {
            shown(map.items[(size_t)i].x, map.items[(size_t)i].y, map.items[(size_t)i].sprite);
        }
    }
    for (int i : sel.npcs) {
        if (i < (int)map.npcs.size() && map.npcs[(size_t)i].on_map()) {
            shown(map.npcs[(size_t)i].x, map.npcs[(size_t)i].y, npc_sprite(map.npcs[(size_t)i]));
        }
    }
}

/* the backgrounds of the tiles, then their foregrounds and decorations, moved by (dx, dy), as far as `parts` takes them; at most `limit`
   of each */
template <class Tiles> void ghost_tiles(Desk &d, const Tiles &tiles, int dx, int dy, int limit)
{
    for (const unsigned part : {(unsigned)PART_FLOOR, (unsigned)PART_FSPRITE, (unsigned)PART_DECOR}) {
        int n = 0;

        if (!(d.picks.selection.mask.parts & part)) {
            continue;
        }
        for (int t : tiles) {
            const Tile &from = d.map.tiles[(size_t)t];
            const bool decor = part == PART_DECOR;
            const int sprite = part == PART_FLOOR ? from.sprite : decor ? from.decor : from.fsprite;
            const int x = t % MAP_SIZE + dx, y = t / MAP_SIZE + dy;

            if (sprite && MapData::inside(x, y) && n++ < limit) {
                d.view.ghosts.push_back({x, y, sprite, decor ? from.decor_x : 0, decor ? from.decor_y : 0});
            }
        }
    }
}

/* whether something selected is on the tile */
bool selected_on(const Desk &d, int x, int y)
{
    const Selection &sel = d.picks.selection.sel;
    const int at = x + y * MAP_SIZE;
    const int item = d.map.item_at(x, y), npc = d.map.npc_at[(size_t)at];

    return sel.tiles.count(at) || (item >= 0 && sel.items.count(item)) || (npc >= 0 && sel.npcs.count(npc));
}

} // namespace

/* ---- the selection ---- */

/* a press inside the selection grabs all of it; elsewhere it selects what is there, which is grabbed too */
void SelectTool::press(Desk &d, const Mouse &m)
{
    const bool modifier = m.shift || m.ctrl;
    SelectUi &ui = d.picks.selection;

    if (modifier || !selected_on(d, m.x, m.y)) {
        SelectMask take = ui.mask;

        if (d.workspace == Workspace::Move) { /* a click takes only the topmost thing it landed on */
            take.npcs = take.npcs && m.found == Found::Npc;
            take.items = take.items && m.found == Found::Item;
            take.tiles =
                    take.tiles && (m.found == Found::Decor || m.found == Found::Fsprite || m.found == Found::Floor);
        }
        Editor::combine(ui.sel, d.editor.select_at(m.x, m.y, take), m.mode());
    }
    if (!modifier && d.workspace == Workspace::Move && selected_on(d, m.x, m.y)) {
        grab.start(m.cx, m.cy);
        moving = ui.sel;
    }
    if (!modifier && d.workspace == Workspace::Terrain && d.world_layer == WorldLayer::Decor && !ui.sel.tiles.empty()) {
        nudge = {true, m.screen_x, m.screen_y};
    }
}

void SelectTool::dragged(const Desk &d, const Mouse &m, int &right, int &down) const
{
    right = nudge.on ? (int)std::lround((m.screen_x - nudge.x) / d.view.camera.zoom) : 0;
    down = nudge.on ? (int)std::lround((m.screen_y - nudge.y) / d.view.camera.zoom) : 0;
}

void SelectTool::press_wand(Desk &d, const Mouse &m)
{
    SelectUi &ui = d.picks.selection;

    Editor::combine(ui.sel, d.editor.select_connected(m.x, m.y, ui.mask), m.mode());
    if (ui.sel.empty()) {
        d.say("Nothing there matches the layers and the flag filter");
    }
}

void SelectTool::step(Desk &d, const Mouse &m)
{
    const int dx = grab.dx(m), dy = grab.dy(m);

    if (nudge.on && !m.down) {
        int right, down;

        dragged(d, m, right, down);
        if (right || down) {
            d.editor.nudge_decor(d.picks.selection.sel.tiles, right, down);
        }
        nudge = {};
    }
    if (!grab.on || m.down) {
        return;
    }
    if (m.acts() && (dx || dy)) { /* let go: they land there, and stay selected */
        const MapData &map = d.map;
        std::vector<std::pair<int, int>> item_to, npc_to;
        Selection items = moving, npcs = moving, moved;
        std::string why;

        items.npcs.clear();
        npcs.items.clear();
        each_thing(map, items, [&](int x, int y, int) { item_to.push_back({x + dx, y + dy}); });
        each_thing(map, npcs, [&](int x, int y, int) { npc_to.push_back({x + dx, y + dy}); });
        if (d.editor.move_selection(moving, dx, dy, why, d.picks.selection.mask)) {
            for (int t : moving.tiles) {
                moved.tiles.insert(t + dx + dy * MAP_SIZE);
            }
            for (const auto &[x, y] : item_to) {
                if (MapData::inside(x, y) && map.item_at(x, y) >= 0) {
                    moved.items.insert(map.item_at(x, y));
                }
            }
            for (const auto &[x, y] : npc_to) {
                const int npc = MapData::inside(x, y) ? map.npc_at[(size_t)x + (size_t)y * MAP_SIZE] : -1;

                if (npc >= 0) {
                    moved.npcs.insert(npc);
                }
            }
            d.picks.selection.sel = moved;
        } else {
            d.say(why);
        }
    }
    cancel(d);
}

void SelectTool::show(Desk &d, const Mouse &m) const
{
    const int dx = grab.dx(m), dy = grab.dy(m);
    MapView &view = d.view;
    int shown = 0, right, down;

    dragged(d, m, right, down);
    if (right || down) { /* where the decorations would hang */
        for (int t : d.picks.selection.sel.tiles) {
            const Tile &from = d.map.tiles[(size_t)t];

            if (from.decor && shown++ < 500) {
                view.ghosts.push_back(
                        {t % MAP_SIZE, t / MAP_SIZE, from.decor, from.decor_x + right, from.decor_y + down});
            }
        }
        shown = 0;
    }
    if (dx || dy) { /* where the grabbed things would land */
        ghost_tiles(d, moving.tiles, dx, dy, 2500);
        each_thing(d.map, moving, [&](int x, int y, int sprite) {
            view.ghosts.push_back({x + dx, y + dy, sprite});
            mark_tile(view, x + dx, y + dy, true);
        });
        for (int t : moving.tiles) {
            if (shown++ < 3000) {
                mark_tile(view, t % MAP_SIZE + dx, t / MAP_SIZE + dy, true);
            }
        }
        shown = 0;
    }
    each_thing(d.map, d.picks.selection.sel,
               [&](int x, int y, int) { /* the tiles are drawn as selected by the view */
                                        if (shown++ < 3000) {
                                            view.markers.push_back({x, y, x, y, 90, 230, 255});
                                        }
               });
}

bool SelectTool::cancel(Desk &)
{
    const bool was = grab.on || nudge.on;

    *this = {};
    return was;
}

/* ---- the rectangle ---- */

bool RegionTool::holds(int x, int y) const
{
    return has && x >= x0 && x <= x1 && y >= y0 && y <= y1;
}

void RegionTool::take(int ax, int ay, int bx, int by)
{
    x0 = std::min(ax, bx);
    y0 = std::min(ay, by);
    x1 = std::max(ax, bx);
    y1 = std::max(ay, by);
}

void RegionTool::press(Desk &d, const Mouse &m)
{
    if (pasting) {
        std::string note;

        if (d.editor.paste(clip, m.x, m.y, note) && note.empty()) {
            has = true;
            take(m.x, m.y, m.x + clip.w - 1, m.y + clip.h - 1);
        } else if (!note.empty()) {
            d.say(note);
        }
    } else if (d.workspace == Workspace::Move && holds(m.x, m.y) && !m.shift && !m.ctrl) {
        moving.start(m.cx, m.cy);
    } else {
        making.start(m.cx, m.cy);
        base = d.picks.selection.sel;
        has = false;
    }
}

void RegionTool::step(Desk &d, const Mouse &m)
{
    const SelectMask &mask = d.picks.selection.mask;

    if (m.down || (!making.on && !moving.on)) {
        return;
    }
    if (making.on && m.over) {
        Selection &sel = d.picks.selection.sel;

        take(making.x, making.y, m.x, m.y);
        has = !m.shift && !m.ctrl; /* a Shift or Ctrl drag only edits the collection */
        sel = base;                /* Ctrl takes the rectangle out of the selection from before the drag */
        Editor::combine(sel, d.editor.select_rect(x0, y0, x1, y1, mask), m.mode());
    } else if (moving.dx(m) || moving.dy(m)) {
        const int nx = x0 + moving.dx(m), ny = y0 + moving.dy(m);
        std::string note;

        if (d.editor.move_region(x0, y0, x1, y1, nx, ny, note, mask) && note.empty()) {
            take(nx, ny, nx + x1 - x0, ny + y1 - y0);
        } else if (!note.empty()) {
            d.say(note);
        }
    }
    making = moving = {};
}

void RegionTool::show(Desk &d, const Mouse &m) const
{
    MapView &view = d.view;

    if (making.on) {
        view.markers.push_back({making.x, making.y, m.over ? m.x : making.x, m.over ? m.y : making.y, 0, 220, 255});
    } else if (has) {
        const int dx = moving.dx(m), dy = moving.dy(m);
        const Uint8 tint = moving.on ? 80 : 0;

        if ((dx || dy) && d.picks.selection.mask.tiles) { /* the rectangle's ground where it lands */
            std::vector<int> tiles;

            for (int y = y0; y <= y1; y++) {
                for (int x = x0; x <= x1; x++) {
                    tiles.push_back(x + y * MAP_SIZE);
                }
            }
            ghost_tiles(d, tiles, dx, dy, 2500);
        }
        view.markers.push_back({x0 + dx, y0 + dy, x1 + dx, y1 + dy, tint, 220, (Uint8)(moving.on ? 80 : 255)});
    }
    if (pasting && m.over) {
        view.markers.push_back({m.x, m.y, m.x + clip.w - 1, m.y + clip.h - 1, 80, 255, 80});
    }
}

bool RegionTool::cancel(Desk &)
{
    const bool was = making.on || moving.on;

    making = moving = {};
    return was;
}

void RegionTool::copy(Desk &d)
{
    if (has) {
        clip = d.editor.copy(x0, y0, x1, y1, d.picks.selection.mask);
        d.say("Copied " + std::to_string(clip.w) + " x " + std::to_string(clip.h) + " tiles");
    }
}

void RegionTool::cut(Desk &d)
{
    if (has) {
        clip = d.editor.cut(x0, y0, x1, y1, d.picks.selection.mask);
        d.say("Cut " + std::to_string(clip.w) + " x " + std::to_string(clip.h) + " tiles");
    }
}

void RegionTool::erase(Desk &d)
{
    if (has) {
        d.editor.cut(x0, y0, x1, y1, d.picks.selection.mask);
    }
}
