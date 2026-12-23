/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include <set>
#include "app/context_menu.h"
#include "imgui.h"
#include "world/map_flags.h"
#include "world/area_names.h"
#include "world/npc_kinds.h"

MapMenu map_menu_at(const MapData &map, int x, int y)
{
    MapMenu m;

    if (!MapData::inside(x, y)) {
        return m;
    }
    m.x = x;
    m.y = y;
    m.item = map.item_at(x, y);
    m.npc = map.npc_at[(size_t)x + (size_t)y * MAP_SIZE];
    m.area = area_index_at(map.areas, x, y);
    return m;
}

std::string map_menu(const char *id, const MapMenu &m, Editor &ed, MapData &map, Workspace ws, ItemUi &items,
                     NpcUi &npcs, SelectUi &sel, AreaUi &areas, MenuJump &jump)
{
    std::string said;

    if (!ImGui::BeginPopup(id)) {
        return said;
    }
    std::string err;
    /* what the menu offers follows the workspace: Move only sends things on to the workspace that edits them; items
       and NPCs are edited in Items and NPCs, areas in Areas, tile commands where tiles are painted */
    const bool move = ws == Workspace::Move;
    const bool with_items = workspace_edits_items(ws), with_npcs = ws == Workspace::Npcs;
    const bool with_areas = ws == Workspace::Areas;
    const bool item_here = m.item >= 0 && !map.items[(size_t)m.item].deleted &&
                           (move || workspace_takes_item(ws, map.items[(size_t)m.item].table));
    const bool npc_here = m.npc >= 0 && map.npcs[(size_t)m.npc].on_map();
    bool offered = (with_items && item_here) || (with_npcs && npc_here) ||
                   (with_areas && m.area >= 0 && m.area < (int)map.areas.size()) || workspace_works_on_tiles(ws);

    if (move) { /* what is highlighted or selected goes to the workspace that edits it, each kind on its own */
        const Tile &t = map.at(m.x, m.y);

        if (t.sprite && ImGui::MenuItem("Edit the background in the Terrain Builder")) {
            jump.go = Workspace::Terrain;
            jump.terrain_tab = 0;
            jump.terrain_sprite = t.sprite;
        }
        if (t.fsprite && ImGui::MenuItem("Edit the foreground in the Terrain Builder")) {
            jump.go = Workspace::Terrain;
            jump.terrain_tab = 1;
            jump.terrain_sprite = t.fsprite;
        }
        if (t.decor && ImGui::MenuItem("Edit the decoration in the Terrain Builder")) {
            jump.go = Workspace::Terrain;
            jump.terrain_tab = 2;
            jump.terrain_sprite = t.decor;
            ed.brush.right = t.decor_x;
            ed.brush.down = t.decor_y;
        }
        std::set<int> its = sel.sel.items, npc_set = sel.sel.npcs;

        if (item_here && !its.count(m.item)) { /* the highlighted one is not part of the selection: it alone */
            its = {m.item};
        }
        if (npc_here && !npc_set.count(m.npc)) {
            npc_set = {m.npc};
        }
        auto live_items = [&](std::set<int> &v) {
            for (auto i = v.begin(); i != v.end();) {
                i = (*i >= (int)map.items.size() || map.items[(size_t)*i].deleted) ? v.erase(i) : std::next(i);
            }
        };
        auto live_npcs = [&](std::set<int> &v) {
            for (auto i = v.begin(); i != v.end();) {
                i = (*i >= (int)map.npcs.size() || !map.npcs[(size_t)*i].on_map()) ? v.erase(i) : std::next(i);
            }
        };

        live_items(its);
        live_npcs(npc_set);
        /* each family of items goes to the workspace that edits it */
        static const struct {
            ItemFamily family;
            Workspace go;
            const char *one, *many;
        } homes[] = {{ItemFamily::Plain, Workspace::Items, "Edit the item in Items", "items in Items"},
                     {ItemFamily::Pentagram, Workspace::Pentagrams, "Edit the pentagram in Pentagrams",
                      "pentagrams in Pentagrams"},
                     {ItemFamily::Portal, Workspace::Portals, "Edit the portal in Portals", "portals in Portals"},
                     {ItemFamily::Spawner, Workspace::Spawners, "Edit the spawner in Spawners", "spawners in Spawners"},
                     {ItemFamily::Loot, Workspace::Loot, "Edit the item giver in Loot", "item givers in Loot"},
                     {ItemFamily::Pole, Workspace::Poles, "Edit the pole in Poles", "poles in Poles"},
                     {ItemFamily::Shrine, Workspace::Shrines, "Edit the shrine in Shrines", "shrines in Shrines"}};

        for (const auto &h : homes) {
            std::set<int> mine;

            for (int i : its) {
                if (family_of(map.items[(size_t)i].table) == h.family) {
                    mine.insert(i);
                }
            }
            if (!mine.empty() &&
                ImGui::MenuItem(mine.size() == 1 ? h.one
                                                 : ("Edit " + std::to_string(mine.size()) + " " + h.many).c_str())) {
                jump.go = h.go;
                jump.route.items = mine;
                items.selected = *mine.begin();
                npcs.selected = -1;
            }
        }
        if (!npc_set.empty() &&
            ImGui::MenuItem(npc_set.size() == 1
                                    ? "Edit the NPC in NPCs"
                                    : ("Edit " + std::to_string(npc_set.size()) + " NPCs in NPCs").c_str())) {
            jump.go = Workspace::Npcs;
            jump.route.npcs = npc_set;
            npcs.selected = *npc_set.begin();
            items.selected = -1;
        }
        offered = offered || t.sprite || t.fsprite || t.decor || !its.empty() || !npc_set.empty();
        if (offered) {
            ImGui::Separator();
        }
    }
    if (with_items && item_here) {
        const PlacedItem &it = map.items[(size_t)m.item];

        ImGui::TextDisabled("Item %d: %s", it.number, it.name.c_str());
        if (ImGui::MenuItem("Edit item")) {
            items.selected = m.item;
            npcs.selected = -1;
            jump.go = Workspace::Items;
        }
        if (ImGui::MenuItem("Duplicate item")) {
            const int copy = ed.duplicate_item(m.item, err);

            if (copy >= 0) {
                items.selected = copy;
                npcs.selected = -1;
            } else {
                said = err;
            }
        }
        if (ImGui::MenuItem("Delete item")) {
            ed.delete_item(m.item);
            items.selected = -1;
        }
        /* what only decorates needs no item: it becomes the tile's decoration, or that of the wall behind it. (The walls
           in front are drawn over the tile: what hangs on their inside stays on it) */
        static const struct {
            const char *label;
            int dx, dy;
        } places[] = {{"Make it a decoration of this tile", 0, 0},
                      {"Hang it on the wall to the upper left", -1, 0},
                      {"Hang it on the wall to the upper right", 0, 1}};

        for (const auto &p : places) {
            const int wx = it.x + p.dx, wy = it.y + p.dy;
            const bool wall = MapData::inside(wx, wy) && is_wall(map.at(wx, wy).fsprite, map.at(wx, wy).flags);
            std::string why;

            if (((p.dx || p.dy) && !wall) || !ed.can_decorate(m.item, p.dx, p.dy, why)) {
                continue;
            }
            if (ImGui::MenuItem(p.label)) {
                ed.make_decor(m.item, p.dx, p.dy, why);
                items.selected = -1;
                said = "it is scenery now, drawn where it was: the Terrain Builder's Decoration tab moves it";
                break; /* (the item is gone) */
            }
        }
        ImGui::Separator();
    }
    if (with_npcs && npc_here) {
        const Npc &n = map.npcs[(size_t)m.npc];

        ImGui::TextDisabled("NPC %d: %s", n.number, n.name.c_str());
        if (ImGui::MenuItem("Edit NPC")) {
            npcs.selected = m.npc;
            items.selected = -1;
            jump.go = Workspace::Npcs;
        }
        if (ImGui::MenuItem("Duplicate NPC")) {
            const int copy = ed.duplicate_npc(m.npc, err);

            if (copy >= 0) {
                npcs.selected = copy;
                items.selected = -1;
            } else {
                said = err;
            }
        }
        if (ImGui::MenuItem("Take off the map")) {
            Selection one;

            one.npcs.insert(m.npc);
            said = missed_note(map, one.npcs);
            ed.take_off_selected_npcs(one);
            npcs.selected = -1;
        }
        ImGui::Separator();
    }
    if (with_areas && m.area >= 0 && m.area < (int)map.areas.size()) {
        ImGui::TextDisabled("Area: %s", map.areas[(size_t)m.area].name.c_str());
        if (ImGui::MenuItem("Edit area")) {
            areas.selected = m.area;
            jump.go = Workspace::Areas;
        }
        if (ImGui::MenuItem("Delete area")) {
            ed.delete_area(m.area);
            areas.selected = -1;
        }
        ImGui::Separator();
    }
    if (workspace_works_on_tiles(ws)) {
        ImGui::TextDisabled("Tile %d, %d", m.x, m.y);
        if (ImGui::MenuItem("Select tile")) {
            sel.sel = ed.select_at(m.x, m.y, sel.mask);
            ed.brush.tool = Tool::Select;
        }
        if (workspace_has_tool(ws, Tool::Pick) && ImGui::MenuItem("Use its sprite and flags as the brush")) {
            ed.pick(m.x, m.y);
            ed.brush.tool = Tool::Pencil;
        }
        if (ws == Workspace::Terrain && ImGui::MenuItem("Clear this tile's sprite")) {
            SelectMask part; /* only the tab's part of the tile */

            part.items = part.npcs = false;
            part.parts = tile_part(ed.brush.layer);
            ed.cut(m.x, m.y, m.x, m.y, part);
        }
    }
    if (!offered) {
        ImGui::TextDisabled("Nothing to do here in %s", workspace_info(ws).name);
    }
    ImGui::EndPopup();
    return said;
}
