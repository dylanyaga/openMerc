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

namespace {

/* the menu while it is open: what lies under it, and what its entries work on */
struct OpenMenu {
    const MapMenu &m;
    Editor &ed;
    MapData &map;
    Workspace ws;
    ItemUi &items;
    NpcUi &npcs;
    SelectUi &sel;
    AreaUi &areas;
    MenuJump &jump;
    std::string said; /* what the status line says about it */

    bool go_entries();
    void paint_entries(const Tile &t);
    void family_entries(const std::set<int> &its);
    void item_entries();
    void decor_entries(const PlacedItem &it);
    void npc_entries();
    void area_entries();
    void tile_entries();

    bool item_here() const /* one this workspace takes */
    {
        return m.item >= 0 && !map.items[(size_t)m.item].deleted &&
               (ws == Workspace::Move || workspace_takes_item(ws, map.items[(size_t)m.item].table));
    }
    bool npc_here() const
    {
        return m.npc >= 0 && map.npcs[(size_t)m.npc].on_map();
    }
    void select_item(int index)
    {
        items.selected = index;
        npcs.selected = -1;
    }
    void select_npc(int index)
    {
        npcs.selected = index;
        items.selected = -1;
    }
};

/* each family of items goes to the workspace that edits it */
const struct {
    ItemFamily family;
    Workspace go;
    const char *one, *many;
} homes[] = {
        {ItemFamily::Plain, Workspace::Items, "Edit the item in Items", "items in Items"},
        {ItemFamily::Pentagram, Workspace::Pentagrams, "Edit the pentagram in Pentagrams", "pentagrams in Pentagrams"},
        {ItemFamily::Portal, Workspace::Portals, "Edit the portal in Portals", "portals in Portals"},
        {ItemFamily::Spawner, Workspace::Spawners, "Edit the spawner in Spawners", "spawners in Spawners"},
        {ItemFamily::Loot, Workspace::Loot, "Edit the item giver in Loot", "item givers in Loot"},
        {ItemFamily::Pole, Workspace::Poles, "Edit the pole in Poles", "poles in Poles"},
        {ItemFamily::Shrine, Workspace::Shrines, "Edit the shrine in Shrines", "shrines in Shrines"}};

/* the parts of the tile that are painted */
void OpenMenu::paint_entries(const Tile &t)
{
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
}

/* items of each family go to the workspace that edits them */
void OpenMenu::family_entries(const std::set<int> &its)
{
    for (const auto &h : homes) {
        std::set<int> mine;

        for (int i : its) {
            if (map.items[(size_t)i].family == h.family) {
                mine.insert(i);
            }
        }
        if (!mine.empty() &&
            ImGui::MenuItem(mine.size() == 1 ? h.one
                                             : ("Edit " + std::to_string(mine.size()) + " " + h.many).c_str())) {
            jump.go = h.go;
            jump.route.items = mine;
            select_item(*mine.begin());
        }
    }
}

/* Move only: what is highlighted or selected goes to the workspace that edits it, each kind on its own; false: nothing */
bool OpenMenu::go_entries()
{
    const Tile &t = map.at(m.x, m.y);
    std::set<int> its = sel.sel.items, npc_set = sel.sel.npcs;

    if (item_here() && !its.count(m.item)) { /* the highlighted one is not part of the selection: it alone */
        its = {m.item};
    }
    if (npc_here() && !npc_set.count(m.npc)) {
        npc_set = {m.npc};
    }
    std::erase_if(its, [&](int i) { return i >= (int)map.items.size() || map.items[(size_t)i].deleted; });
    std::erase_if(npc_set, [&](int i) { return i >= (int)map.npcs.size() || !map.npcs[(size_t)i].on_map(); });
    paint_entries(t);
    family_entries(its);
    if (!npc_set.empty() &&
        ImGui::MenuItem(npc_set.size() == 1 ? "Edit the NPC in NPCs"
                                            : ("Edit " + std::to_string(npc_set.size()) + " NPCs in NPCs").c_str())) {
        jump.go = Workspace::Npcs;
        jump.route.npcs = npc_set;
        select_npc(*npc_set.begin());
    }
    if (!t.sprite && !t.fsprite && !t.decor && its.empty() && npc_set.empty()) {
        return false;
    }
    ImGui::Separator();
    return true;
}

/* what only decorates needs no item: it becomes the tile's decoration, or that of the wall behind it. (The walls in front
   are drawn over the tile: what hangs on their inside stays on it) */
void OpenMenu::decor_entries(const PlacedItem &it)
{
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
}

void OpenMenu::item_entries()
{
    const PlacedItem &it = map.items[(size_t)m.item];

    ImGui::TextDisabled("Item %d: %s", it.number, it.name.c_str());
    if (ImGui::MenuItem("Edit item")) { /* here: the menu offers only what this workspace edits */
        select_item(m.item);
    }
    if (ImGui::MenuItem("Duplicate item")) {
        std::string err;
        const int copy = ed.duplicate_item(m.item, err);

        if (copy >= 0) {
            select_item(copy);
        } else {
            said = err;
        }
    }
    if (ImGui::MenuItem("Delete item")) {
        ed.delete_item(m.item);
        items.selected = -1;
    }
    decor_entries(it);
    ImGui::Separator();
}

void OpenMenu::npc_entries()
{
    const Npc &n = map.npcs[(size_t)m.npc];

    ImGui::TextDisabled("NPC %d: %s", n.number, n.name.c_str());
    if (ImGui::MenuItem("Edit NPC")) {
        select_npc(m.npc);
        jump.go = Workspace::Npcs;
    }
    if (ImGui::MenuItem("Duplicate NPC")) {
        std::string err;
        const int copy = ed.duplicate_npc(m.npc, err);

        if (copy >= 0) {
            select_npc(copy);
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

void OpenMenu::area_entries()
{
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

void OpenMenu::tile_entries()
{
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

} // namespace

std::string map_menu(const char *id, const MapMenu &m, Editor &ed, MapData &map, Workspace ws, ItemUi &items,
                     NpcUi &npcs, SelectUi &sel, AreaUi &areas, MenuJump &jump)
{
    if (!ImGui::BeginPopup(id)) {
        return "";
    }
    /* what the menu offers follows the workspace: Move only sends things on to the workspace that edits them; items
       and NPCs are edited in Items and NPCs, areas in Areas, tile commands where tiles are painted */
    OpenMenu menu{m, ed, map, ws, items, npcs, sel, areas, jump, ""};
    bool offered = ws == Workspace::Move && menu.go_entries();
    const auto offer = [&](bool here, void (OpenMenu::*entries)()) {
        if (here) {
            (menu.*entries)();
            offered = true;
        }
    };

    offer(workspace_edits_items(ws) && menu.item_here(), &OpenMenu::item_entries);
    offer(ws == Workspace::Npcs && menu.npc_here(), &OpenMenu::npc_entries);
    offer(ws == Workspace::Areas && m.area >= 0 && m.area < (int)map.areas.size(), &OpenMenu::area_entries);
    offer(workspace_works_on_tiles(ws), &OpenMenu::tile_entries);
    if (!offered) {
        ImGui::TextDisabled("Nothing to do here in %s", workspace_info(ws).name);
    }
    ImGui::EndPopup();
    return menu.said;
}
