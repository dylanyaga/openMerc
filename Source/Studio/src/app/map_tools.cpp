/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
#include "app/map_tools.h"

#include <algorithm>
#include "app/desk.h"
#include "app/workspace_parts.h"
#include "view/projection.h"
#include "world/area_names.h"

void mark_tile(MapView &view, int x, int y, bool ok)
{
    view.markers.push_back({x, y, x, y, (Uint8)(ok ? 80 : 255), (Uint8)(ok ? 255 : 60), 80});
}

/* ---- painting ---- */

void PaintTool::press(Desk &d, const Mouse &m)
{
    Editor &ed = d.editor;

    if (ed.brush.tool == Tool::Pencil) {
        ed.begin_stroke();
        ed.stroke_to(m.x, m.y);
    } else if (ed.brush.tool == Tool::Rect) {
        rect.start(m.x, m.y);
    } else if (ed.brush.tool == Tool::Fill) {
        std::string why;

        if (!ed.fill(m.x, m.y, why)) {
            d.say(why);
        }
    } else if (ed.brush.tool == Tool::Pick) {
        ed.pick(m.x, m.y);
        d.panels.scroll_to = ed.brush.sprite; /* the palette follows the eyedropper */
        ed.brush.tool = Tool::Pencil;
    }
}

void PaintTool::step(Desk &d, const Mouse &m)
{
    if (d.editor.stroking()) {
        if (!m.down || d.view.grabbing) {
            d.editor.end_stroke();
        } else if (m.acts()) {
            d.editor.stroke_to(m.x, m.y);
        }
    }
    if (rect.on && !m.down) {
        if (m.acts()) {
            d.editor.paint_rect(rect.x, rect.y, m.x, m.y);
        }
        rect = {};
    }
}

void PaintTool::show(Desk &d, const Mouse &m) const
{
    const Brush &b = d.editor.brush;

    if (!m.over) {
        return;
    }
    if (rect.on) {
        d.view.markers.push_back({rect.x, rect.y, m.x, m.y, 255, 200, 0});
        return;
    }
    const int n = b.tool == Tool::Pencil ? std::clamp(b.size, 1, 9) : 1;

    if (b.layer == Layer::Decor && b.sprite && b.tool == Tool::Pencil) { /* where it would hang */
        d.view.ghosts.push_back({m.x, m.y, b.sprite, b.right, b.down});
    }
    d.view.markers.push_back({m.x - (n - 1) / 2, m.y - (n - 1) / 2, m.x + n / 2, m.y + n / 2, 255, 200, 0});
}

bool PaintTool::cancel(Desk &d)
{
    const bool was = rect.on || d.editor.stroking();

    if (d.editor.stroking()) {
        d.editor.cancel_stroke();
    }
    rect = {};
    return was;
}

/* ---- the named areas ---- */

void AreaTool::press_new(const Mouse &m)
{
    fresh.start(m.x, m.y);
}

void AreaTool::press_choose(Desk &d, const Mouse &m)
{
    AreaUi &ui = d.picks.areas;
    MapView &view = d.view;
    const int on_handle = ui.selected >= 0 ? view.area_handle_at(m.screen_x, m.screen_y) : -1;
    const int label = view.options.area_names ? view.area_label_at(m.screen_x, m.screen_y) : -1;

    if (on_handle >= 0) {
        ui.form = ui.base = d.map.areas[(size_t)ui.selected];
        ui.form_for = ui.selected;
        handle.start(m.cx, m.cy);
        ui.dragging = true;
        view.active_handle = on_handle;
        view.area_override = &ui.form;
    } else if (label >= 0) {
        ui.selected = label;
    } else if (m.over) { /* inside an area: the smallest one there; outside all: none */
        ui.selected = area_index_at(d.map.areas, m.x, m.y);
    }
}

void AreaTool::step(Desk &d, const Mouse &m)
{
    AreaUi &ui = d.picks.areas;

    if (fresh.on && !m.down) {
        if (m.acts()) {
            std::string why;
            const int made = d.editor.add_area({std::min(fresh.x, m.x), std::min(fresh.y, m.y), std::max(fresh.x, m.x),
                                                std::max(fresh.y, m.y), "New area", 0},
                                               why);

            if (made >= 0) {
                ui.selected = made;
                d.editor.brush.tool = Tool::Select;
            }
            d.say(made >= 0 ? "New area created. Enter its name in the form on the right." : why);
        }
        fresh = {};
    }
    if (!handle.on) {
        return;
    }
    if (m.over) {
        const int sx = MapView::area_handle_sx(d.view.active_handle),
                  sy = MapView::area_handle_sy(d.view.active_handle);
        const Area &was = ui.base;

        if (sx < 0) {
            ui.form.x1 = std::clamp(was.x1 + handle.dx(m), 0, ui.form.x2);
        } else if (sx > 0) {
            ui.form.x2 = std::clamp(was.x2 + handle.dx(m), ui.form.x1, MAP_SIZE - 1);
        }
        if (sy < 0) {
            ui.form.y1 = std::clamp(was.y1 + handle.dy(m), 0, ui.form.y2);
        } else if (sy > 0) {
            ui.form.y2 = std::clamp(was.y2 + handle.dy(m), ui.form.y1, MAP_SIZE - 1);
        }
    }
    if (!m.down) {
        std::string why;

        if (!d.editor.edit_area(ui.selected, ui.form, why)) {
            d.say(why);
        }
        cancel(d); /* the form shows the area as it is now */
    }
}

void AreaTool::show(Desk &d, const Mouse &m) const
{
    if (fresh.on) {
        d.view.markers.push_back({fresh.x, fresh.y, m.over ? m.x : fresh.x, m.over ? m.y : fresh.y, 255, 200, 0});
    }
}

bool AreaTool::cancel(Desk &d)
{
    const bool was = fresh.on || handle.on;
    AreaUi &ui = d.picks.areas;

    if (handle.on) {
        ui.form = ui.base = d.map.areas[(size_t)ui.selected];
        ui.dragging = false;
        d.view.active_handle = -1;
        d.view.area_override = nullptr;
    }
    fresh = handle = {};
    return was;
}

/* ---- one item or NPC ---- */

void ThingTool::press(Desk &d, const Mouse &m)
{
    const bool placing = d.tools.tool(d) == Tool::Item;
    const SelectMask &mask = d.picks.selection.mask;
    ItemUi &items = d.picks.items;
    NpcUi &npcs = d.picks.npcs;
    const int npc_here = mask.npcs || placing ? d.map.npc_at[(size_t)m.x + (size_t)m.y * MAP_SIZE] : -1;
    int item_here = mask.items || placing ? d.map.item_at(m.x, m.y) : -1;
    std::string why;

    if (item_here >= 0 && !workspace_takes_item(d.workspace, d.map.items[(size_t)item_here].table)) {
        item_here = -1; /* another family's item: edited in its own workspace */
    }
    if (npcs.armed >= 0 && placing) {
        const int made = d.editor.add_npc(npcs.armed, m.x, m.y, why, npcs.armed_own);

        if (made >= 0) {
            npcs.selected = made;
            items.selected = -1;
        } else {
            d.say(why);
        }
    } else if (npc_here >= 0 && items.armed < 0) {
        npcs.selected = npc = npc_here;
        items.selected = -1;
        grab.start(m.cx, m.cy);
    } else if (item_here >= 0) {
        items.selected = item = item_here;
        npcs.selected = -1;
        grab.start(m.cx, m.cy);
    } else if (placing && items.armed >= 0) {
        const int made = d.editor.add_item(items.armed, m.x, m.y, why, items.armed_own);

        if (made < 0) {
            d.say(why);
        } else {
            items.selected = made;
            npcs.selected = -1;
        }
    } else {
        items.selected = npcs.selected = -1;
    }
}

void ThingTool::target(const Desk &d, const Mouse &m, int &x, int &y) const
{
    x = std::clamp((item >= 0 ? d.map.items[(size_t)item].x : d.map.npcs[(size_t)npc].x) + grab.dx(m), 0, MAP_SIZE - 1);
    y = std::clamp((item >= 0 ? d.map.items[(size_t)item].y : d.map.npcs[(size_t)npc].y) + grab.dy(m), 0, MAP_SIZE - 1);
}

void ThingTool::step(Desk &d, const Mouse &m)
{
    if (!grab.on || m.down) {
        return;
    }
    if (m.acts() && (grab.dx(m) || grab.dy(m))) { /* the drop */
        int x, y;
        std::string why;

        target(d, m, x, y);
        if (!(item >= 0 ? d.editor.move_item(item, x, y, why) : d.editor.move_npc(npc, x, y, why))) {
            d.say(why);
        }
    }
    cancel(d);
}

void ThingTool::show(Desk &d, const Mouse &m) const
{
    const MapData &map = d.map;
    const ItemUi &items = d.picks.items;
    const NpcUi &npcs = d.picks.npcs;
    MapView &view = d.view;
    std::string ignored;

    if (items.selected >= 0 && !map.items[(size_t)items.selected].deleted) {
        const PlacedItem &sel = map.items[(size_t)items.selected];

        view.markers.push_back({sel.x, sel.y, sel.x, sel.y, 0, 220, 255});
    }
    if (npcs.selected >= 0 && map.npcs[(size_t)npcs.selected].on_map()) {
        const Npc &sel = map.npcs[(size_t)npcs.selected];

        view.markers.push_back({sel.x, sel.y, sel.x, sel.y, 255, 120, 255});
    }
    if (!m.over) {
        return;
    }
    if (grab.on) {
        int x, y;

        target(d, m, x, y);
        if (item >= 0) { /* on a table it lies as high as the table is */
            view.ghosts.push_back({x, y, map.items[(size_t)item].sprite, map.at(x, y).item_x, map.at(x, y).item_y});
        } else {
            view.ghosts.push_back({x, y, npc_sprite(map.npcs[(size_t)npc])});
        }
        mark_tile(view, x, y,
                  item >= 0 ? d.editor.can_place(item, x, y, ignored) : d.editor.can_place_npc(npc, x, y, ignored));
    } else if (npcs.armed >= 0) {
        view.ghosts.push_back({m.x, m.y, npc_sprite(map.npcs[(size_t)npcs.armed])});
        mark_tile(view, m.x, m.y, d.editor.can_place_npc(-1, m.x, m.y, ignored));
    } else if (items.armed >= 0) {
        if (const int sprite = template_sprite(map, items.armed)) {
            view.ghosts.push_back({m.x, m.y, sprite, map.at(m.x, m.y).item_x, map.at(m.x, m.y).item_y});
        }
        mark_tile(view, m.x, m.y, d.editor.can_place(-1, m.x, m.y, ignored));
    }
}

bool ThingTool::cancel(Desk &)
{
    const bool was = grab.on;

    *this = {};
    return was;
}

/* ---- which tool it is ---- */

Tool MapTools::tool(const Desk &d) const
{
    const Tool t = d.editor.brush.tool;
    const bool grabs = t == Tool::Pencil || t == Tool::Rect || t == Tool::Fill || t == Tool::Pick || t == Tool::Wand;

    return hold && grabs ? Tool::Select : t;
}

bool MapTools::picks(const Desk &d) const
{
    const Tool t = tool(d);

    return (t == Tool::Select || t == Tool::Item) &&
           (workspace_edits_items(d.workspace) || d.workspace == Workspace::Npcs);
}

bool MapTools::dragging() const
{
    return thing.grab.on || select.grab.on || select.nudge.on || region.moving.on;
}

bool MapTools::stretching() const
{
    return paint.rect.on || region.making.on;
}

void MapTools::press(Desk &d, const Mouse &m)
{
    const Placer *placer = workspace_parts(d.workspace).placer;

    if (!m.ready || !m.free) {
        return;
    }
    if (d.workspace == Workspace::Areas && tool(d) == Tool::Select) { /* a handle can lie outside the map */
        area.press_choose(d, m);
        return;
    }
    if (!m.over) {
        return;
    }
    if (d.picks.items.pick.active()) {
        std::string why;

        if (!finish_pick(d.editor, d.map, d.picks.items, m.cx, m.cy, why)) {
            d.say(why);
        }
        return;
    }
    if (m.alt && d.workspace == Workspace::Portals) { /* to where the portal leads, or back to a portal */
        int x = 0, y = 0;

        if (portal_jump(d.map, d.picks.portals, m.cx, m.cy, x, y)) {
            d.view.centre_on(x, y);
        } else {
            d.say("No portal here, and nothing leads to this tile");
        }
        return;
    }
    switch (tool(d)) {
    case Tool::Pencil:
    case Tool::Rect:
    case Tool::Fill:
    case Tool::Pick:
        paint.press(d, m);
        break;
    case Tool::Area:
        area.press_new(m);
        break;
    case Tool::Wand:
        select.press_wand(d, m);
        break;
    case Tool::Region:
        region.press(d, m);
        break;
    case Tool::Item:
        if (placer) {
            placer->press(d, m);
        } else if (picks(d)) {
            thing.press(d, m);
        }
        break;
    case Tool::Select:
        select.press(d, m);
        if (picks(d)) {
            thing.press(d, m);
        }
        break;
    }
}

void MapTools::step(Desk &d, const Mouse &m)
{
    const Tool now = tool(d);

    if (now != Tool::Area) {
        area.fresh = {};
    }
    if (now != Tool::Region) {
        region.pasting = false;
        region.making = region.moving = {};
    }
    if (now != Tool::Item) {
        d.picks.portals.second = false;
    }
    paint.step(d, m);
    area.step(d, m);
    thing.step(d, m);
    select.step(d, m);
    region.step(d, m);
}

void MapTools::show(Desk &d, const Mouse &m) const
{
    const Tool now = tool(d);
    const Placer *placer = workspace_parts(d.workspace).placer;

    if (now == Tool::Pencil || now == Tool::Rect || now == Tool::Fill || now == Tool::Pick) {
        paint.show(d, m);
    }
    area.show(d, m);
    if (picks(d)) {
        thing.show(d, m);
    }
    if (now == Tool::Select || now == Tool::Region || now == Tool::Wand) {
        select.show(d, m);
    }
    if (now == Tool::Region) {
        region.show(d, m);
    }
    if (now == Tool::Item && placer) {
        placer->show(d, m);
    }
    if (m.over && d.picks.items.pick.active()) { /* the tile the click will take */
        d.view.markers.push_back({m.cx, m.cy, m.cx, m.cy, 255, 255, 0});
    }
}

bool MapTools::cancel_drags(Desk &d)
{
    bool was = paint.cancel(d);

    was |= area.cancel(d);
    was |= thing.cancel(d);
    was |= select.cancel(d);
    was |= region.cancel(d);
    return was;
}

void MapTools::cancel_all(Desk &d)
{
    cancel_drags(d);
    region = {};
    d.picks.portals.second = false;
}

void MapTools::escape(Desk &d)
{
    ItemUi &items = d.picks.items;
    NpcUi &npcs = d.picks.npcs;

    if (cancel_drags(d)) {
        return;
    }
    if (items.armed >= 0 || npcs.armed >= 0) {
        items.arm(-1);
        npcs.arm(-1);
    } else if (region.pasting) {
        region.pasting = false;
    } else if (items.pick.active()) {
        items.pick = {};
    } else if (d.picks.portals.second) { /* the first click is taken back: nothing was placed yet */
        d.picks.portals.second = false;
    } else {
        const Tool now = tool(d);

        d.view.selected_x = d.view.selected_y = -1;
        items.selected = npcs.selected = d.picks.areas.selected = -1;
        region.has = false;
        if (now == Tool::Select || now == Tool::Region || now == Tool::Wand) {
            d.picks.selection.sel.clear();
        }
    }
}
