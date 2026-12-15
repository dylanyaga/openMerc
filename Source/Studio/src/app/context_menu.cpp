/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "app/context_menu.h"
#include "imgui.h"
#include "world/area_names.h"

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
                     NpcUi &npcs, SelectUi &sel, AreaUi &areas, std::optional<Workspace> &go)
{
    std::string said;

    if (!ImGui::BeginPopup(id)) {
        return said;
    }
    std::string err;
    /* what the menu offers follows the workspace: items in World and Items, NPCs in World and NPCs, areas in Areas,
       tile commands in the workspaces that work on tiles */
    const bool world = ws == Workspace::Terrain;
    const bool with_items = world || ws == Workspace::Items, with_npcs = world || ws == Workspace::Npcs;
    const bool with_areas = ws == Workspace::Areas;
    const bool offered = (with_items && m.item >= 0 && !map.items[(size_t)m.item].deleted) ||
                         (with_npcs && m.npc >= 0 && map.npcs[(size_t)m.npc].on_map()) ||
                         (with_areas && m.area >= 0 && m.area < (int)map.areas.size()) || workspace_works_on_tiles(ws);

    if (with_items && m.item >= 0 && !map.items[(size_t)m.item].deleted) {
        const PlacedItem &it = map.items[(size_t)m.item];

        ImGui::TextDisabled("Item %d: %s", it.number, it.name.c_str());
        if (ImGui::MenuItem("Edit item")) {
            items.selected = m.item;
            npcs.selected = -1;
            go = Workspace::Items;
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
        ImGui::Separator();
    }
    if (with_npcs && m.npc >= 0 && map.npcs[(size_t)m.npc].on_map()) {
        const Npc &n = map.npcs[(size_t)m.npc];

        ImGui::TextDisabled("NPC %d: %s", n.number, n.name.c_str());
        if (ImGui::MenuItem("Edit NPC")) {
            npcs.selected = m.npc;
            items.selected = -1;
            go = Workspace::Npcs;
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
            ed.take_off_selected_npcs(one);
            npcs.selected = -1;
        }
        ImGui::Separator();
    }
    if (with_areas && m.area >= 0 && m.area < (int)map.areas.size()) {
        ImGui::TextDisabled("Area: %s", map.areas[(size_t)m.area].name.c_str());
        if (ImGui::MenuItem("Edit area")) {
            areas.selected = m.area;
            go = Workspace::Areas;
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
        if (world && ImGui::MenuItem("Clear tile")) {
            SelectMask tile_only;

            tile_only.items = tile_only.npcs = false;
            ed.cut(m.x, m.y, m.x, m.y, tile_only);
        }
    }
    if (!offered) {
        ImGui::TextDisabled("Nothing to do here in %s", workspace_info(ws).name);
    }
    ImGui::EndPopup();
    return said;
}
