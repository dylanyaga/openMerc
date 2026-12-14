/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "app/workspace.h"
#include <algorithm>
#include <cctype>

namespace {

ViewOptions preset(bool floors, bool objects, bool items, bool npcs)
{
    ViewOptions o;

    o.show_floors = floors;
    o.show_objects = objects;
    o.show_items = items;
    o.show_npcs = npcs;
    return o;
}

ViewOptions with_flags(ViewOptions o)
{
    o.transparent_walls = true;
    return o;
}

ViewOptions with_zones(ViewOptions o)
{
    o.zone_overlay = true;
    return o;
}

ViewOptions with_areas(ViewOptions o)
{
    o.area_names = true;
    return o;
}

SelectMask layers(bool tiles, bool items, bool npcs)
{
    SelectMask m;

    m.tiles = tiles;
    m.items = items;
    m.npcs = npcs;
    return m;
}

const WorkspaceInfo TABLE[WORKSPACES] = {
        {Workspace::Terrain,
         "Terrain",
         "Floors, walls and objects: paint the ground and what stands on it",
         {Tool::Select, Tool::Pencil, Tool::Rect, Tool::Fill, Tool::Pick, Tool::Region},
         6,
         true,
         Layer::Floor,
         layers(true, true, false),
         preset(true, true, true, false)},
        {Workspace::Flags,
         "Flags",
         "Tile flags: paint one flag, or select tiles and set or clear their flags together",
         {Tool::Select, Tool::Wand, Tool::Region, Tool::Pencil, Tool::Rect, Tool::Fill},
         6,
         true,
         Layer::Flags,
         layers(true, false, false),
         with_flags(preset(true, true, false, false))},
        {Workspace::Zones,
         "Zones",
         "Weather zones: paint which zone each tile belongs to",
         {Tool::Select, Tool::Wand, Tool::Pencil, Tool::Rect, Tool::Fill, Tool::Pick},
         6,
         true,
         Layer::Zone,
         layers(true, false, false),
         with_zones(preset(true, true, false, false))},
        {Workspace::Areas,
         "Areas",
         "The named areas: choose one, drag its edges, rename it",
         {Tool::Select, Tool::Area},
         2,
         true,
         Layer::Flags,
         layers(false, false, false),
         with_areas(preset(true, true, false, false))},
        {Workspace::Items,
         "Items",
         "Placed items: place from the templates, move, edit",
         {Tool::Select, Tool::Item, Tool::Region},
         3,
         true,
         Layer::Flags,
         layers(false, true, false),
         preset(true, true, true, false)},
        {Workspace::Npcs,
         "NPCs",
         "Characters on the map: place from the templates, move, edit",
         {Tool::Select, Tool::Item},
         2,
         true,
         Layer::Flags,
         layers(false, false, true),
         preset(true, true, false, true)},
        {Workspace::Recipes,
         "Recipes",
         "Crafting: what two items make together, and what a soulstone can hold",
         {},
         0,
         false,
         Layer::Flags,
         layers(false, false, false),
         preset(true, true, false, false)},
};

} // namespace

const WorkspaceInfo &workspace_info(Workspace w)
{
    return TABLE[(int)w];
}

bool workspace_named(const std::string &name, Workspace &out)
{
    std::string n;

    for (char c : name) {
        n += (char)std::tolower((unsigned char)c);
    }
    for (const WorkspaceInfo &w : TABLE) {
        std::string full;

        for (const char *p = w.name; *p; p++) {
            full += (char)std::tolower((unsigned char)*p);
        }
        if (!n.empty() && full.compare(0, n.size(), n) == 0) {
            out = w.id;
            return true;
        }
    }
    return false;
}

bool workspace_has_tool(Workspace w, Tool t)
{
    const WorkspaceInfo &i = workspace_info(w);

    return std::find(i.tools.begin(), i.tools.begin() + i.tool_count, t) != i.tools.begin() + i.tool_count;
}

Tool workspace_tool(Workspace w, Tool current)
{
    return workspace_has_tool(w, current) || workspace_info(w).tool_count == 0 ? current : workspace_info(w).tools[0];
}

Layer workspace_layer(Workspace w, Layer current)
{
    if (w == Workspace::Terrain) {
        return current == Layer::Object ? Layer::Object : Layer::Floor;
    }
    return workspace_info(w).layer;
}

bool workspace_works_on_tiles(Workspace w)
{
    return w == Workspace::Terrain || w == Workspace::Flags || w == Workspace::Zones;
}

const char *tool_name(Tool t)
{
    switch (t) {
    case Tool::Select:
        return "Select";
    case Tool::Pencil:
        return "Pencil";
    case Tool::Rect:
        return "Rectangle";
    case Tool::Fill:
        return "Fill";
    case Tool::Pick:
        return "Pick";
    case Tool::Item:
        return "Place";
    case Tool::Region:
        return "Rectangle select";
    case Tool::Wand:
        return "Wand";
    case Tool::Area:
        return "New area";
    }
    return "";
}
