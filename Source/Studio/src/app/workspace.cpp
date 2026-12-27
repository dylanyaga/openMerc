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
#include "world/text_search.h"
#include <algorithm>

namespace {

ViewOptions preset(bool floors, bool objects, bool items, bool npcs)
{
    ViewOptions o;

    o.show_floors = floors;
    o.show_fsprites = objects;
    o.show_items = items;
    o.show_npcs = npcs;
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
         "Terrain Builder",
         "Terrain",
         "Paints and fills the map's background (ground), foreground (walls, trees, objects) and decorations, one tab "
         "at "
         "a time",
         {Tool::Pencil, Tool::Rect, Tool::Fill, Tool::Pick, Tool::Select, Tool::Region},
         6,
         true,
         Layer::Floor,
         layers(true, false, false),
         preset(true, true, true, true),
         ItemFamily::Plain,
         1},
        {Workspace::Move,
         "Move",
         "Move",
         "Moves, copies and deletes parts of the map: background, foreground, decorations, items and NPCs, chosen by "
         "checkboxes",
         {Tool::Select, Tool::Region},
         2,
         true,
         Layer::Flags,
         layers(true, true, true),
         preset(true, true, true, true),
         ItemFamily::Plain,
         2},
        {Workspace::Flags,
         "Flags",
         "Flags",
         "Tile flags: paint one flag, or select tiles and set or clear their flags together",
         {Tool::Select, Tool::Wand, Tool::Region, Tool::Pencil, Tool::Rect, Tool::Fill},
         6,
         true,
         Layer::Flags,
         layers(true, false, false),
         preset(true, true, true, true),
         ItemFamily::Plain,
         3},
        {Workspace::Zones,
         "Zones",
         "Zones",
         "Weather zones: paint which zone each tile belongs to",
         {Tool::Select, Tool::Wand, Tool::Pencil, Tool::Rect, Tool::Fill, Tool::Pick},
         6,
         true,
         Layer::Zone,
         layers(true, false, false),
         preset(true, true, true, true),
         ItemFamily::Plain,
         4},
        {Workspace::Areas,
         "Areas",
         "Areas",
         "The named areas: choose one, drag its edges, rename it",
         {Tool::Select, Tool::Area},
         2,
         true,
         Layer::Flags,
         layers(false, false, false),
         preset(true, true, true, true),
         ItemFamily::Plain,
         5},
        {Workspace::Items,
         "Items",
         "Items",
         "Placed items: place one of a kind, move, edit",
         {Tool::Select, Tool::Item, Tool::Region},
         3,
         true,
         Layer::Flags,
         layers(false, true, false),
         preset(true, true, true, true),
         ItemFamily::Plain,
         6},
        {Workspace::Pentagrams,
         "Pentagrams",
         "Pents",
         "The pentagram items: where they stand, their number and their level (which sets what they spawn)",
         {Tool::Select, Tool::Item, Tool::Region},
         3,
         true,
         Layer::Flags,
         layers(false, true, false),
         preset(true, true, true, true),
         ItemFamily::Pentagram,
         9},
        {Workspace::Portals,
         "Portals",
         "Portals",
         "Holes, ladders, portals and floor traps: where each leads, which lead back, and moving the way through",
         {Tool::Select, Tool::Item, Tool::Region},
         3,
         true,
         Layer::Flags,
         layers(false, true, false),
         preset(true, true, true, true),
         ItemFamily::Portal,
         0},
        {Workspace::Spawners,
         "Spawners",
         "Spawn",
         "Skulls, graves, crystals, webs and green balls: what each calls up, how many, and where",
         {Tool::Select, Tool::Item, Tool::Region},
         3,
         true,
         Layer::Flags,
         layers(false, true, false),
         preset(true, true, true, true),
         ItemFamily::Spawner,
         -1},
        {Workspace::Loot,
         "Loot",
         "Loot",
         "Chests, flowers and other item givers: what each can give and how likely",
         {Tool::Select, Tool::Item, Tool::Region},
         3,
         true,
         Layer::Flags,
         layers(false, true, false),
         preset(true, true, true, true),
         ItemFamily::Loot,
         -1},
        {Workspace::Poles,
         "Poles",
         "Poles",
         "The experience poles: where they stand, how much each gives, the bit each is remembered by; new poles",
         {Tool::Select, Tool::Item},
         2,
         true,
         Layer::Flags,
         layers(false, true, false),
         preset(true, true, true, true),
         ItemFamily::Pole,
         -1},
        {Workspace::Shrines,
         "Shrines",
         "Shrines",
         "The shrines of Kwai that make a Seyan'Du's sword stronger: where they stand and their bit; a new shrine is "
         "built with its room",
         {Tool::Select, Tool::Item},
         2,
         true,
         Layer::Flags,
         layers(false, true, false),
         preset(true, true, true, true),
         ItemFamily::Shrine,
         -1},
        {Workspace::Npcs,
         "NPCs",
         "NPCs",
         "Characters on the map: place one of a kind, move, edit",
         {Tool::Select, Tool::Item},
         2,
         true,
         Layer::Flags,
         layers(false, false, true),
         preset(true, true, true, true),
         ItemFamily::Plain,
         7},
        {Workspace::Quests,
         "Quests",
         "Quests",
         "What NPCs ask of players, and what they give for it",
         {},
         0,
         false,
         Layer::Flags,
         layers(false, false, false),
         preset(true, true, true, true),
         ItemFamily::Plain,
         -1},
        {Workspace::Dialogue,
         "Dialogue",
         "Dialogue",
         "What NPCs answer to what is said to them, the riddles and the notes on the labyrinth's switches",
         {},
         0,
         false,
         Layer::Flags,
         layers(false, false, false),
         preset(true, true, true, true),
         ItemFamily::Plain,
         -1},
        {Workspace::Recipes,
         "Recipes",
         "Recipes",
         "Crafting: what two items make together, and what a soulstone can hold",
         {},
         0,
         false,
         Layer::Flags,
         layers(false, false, false),
         preset(true, true, true, true),
         ItemFamily::Plain,
         8},
        {Workspace::Art,
         "Art",
         "Art",
         "New pictures for the game: add them, fit them, see them move",
         {},
         0,
         false,
         Layer::Flags,
         layers(false, false, false),
         preset(true, true, true, true),
         ItemFamily::Plain,
         -1},
        {Workspace::Players,
         "Players",
         "Players",
         "The players of a server's world: look at one, change them, make their login file",
         {},
         0,
         false,
         Layer::Flags,
         layers(false, false, false),
         preset(true, true, true, true),
         ItemFamily::Plain,
         -1},
};

} // namespace

const WorkspaceInfo &workspace_info(Workspace w)
{
    return TABLE[(int)w];
}

Workspace workspace_at(int i)
{
    const int npcs = (int)Workspace::Npcs, after = (int)Workspace::Items + 1;

    if (i == after) {
        return Workspace::Npcs;
    }
    return (Workspace)(i > after && i <= npcs ? i - 1 : i);
}

bool workspace_named(const std::string &name, Workspace &out)
{
    for (const WorkspaceInfo &w : TABLE) {
        if (!name.empty() && lower_text(w.name).starts_with(lower_text(name))) {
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
        return current == Layer::Fsprite || current == Layer::Decor ? current : Layer::Floor;
    }
    return workspace_info(w).layer;
}

bool workspace_edits_items(Workspace w)
{
    return w == Workspace::Items || w == Workspace::Pentagrams || w == Workspace::Portals || w == Workspace::Spawners ||
           w == Workspace::Loot || w == Workspace::Poles || w == Workspace::Shrines;
}

bool workspace_takes_item(Workspace w, const TomlTable &item)
{
    return !workspace_edits_items(w) || family_of(item) == workspace_info(w).family;
}

int workspace_key_digit(Workspace w)
{
    return workspace_info(w).key;
}

bool workspace_works_on_tiles(Workspace w)
{
    return w == Workspace::Terrain || w == Workspace::Move || w == Workspace::Flags || w == Workspace::Zones;
}

const char *tool_name(Tool t)
{
    switch (t) {
    case Tool::Select:
        return "Select";
    case Tool::Pencil:
        return "Pencil";
    case Tool::Rect:
        return "Rectangle fill";
    case Tool::Fill:
        return "Fill";
    case Tool::Pick:
        return "Eyedropper";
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
