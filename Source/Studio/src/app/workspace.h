/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The editor's workspaces: one screen per kind of work (terrain builder, move, flags, zones, areas, items, pentagrams, NPCs). A workspace has its
   own tools, the layer its brush paints, the layers a selection takes and the map overlays it starts with; the left
   panel, the right panel and the map bar show only what its work needs. */
#ifndef STUDIO_WORKSPACE_H
#define STUDIO_WORKSPACE_H

#include <array>
#include <string>
#include "edit/editor.h"
#include "view/map_view.h"

enum class Workspace {
    Terrain, /* the Terrain Builder: paints and fills floors and fsprites */
    Move,    /* moves, copies and deletes parts of the map: floors, fsprites, items and NPCs */
    Flags,
    Zones,
    Areas,
    Items,
    Pentagrams, /* the pentagram items: number and level */
    Portals,    /* everything that takes you somewhere: where it leads, which portals lead back */
    Spawners,   /* everything that calls creatures up: skulls, graves, crystals, webs */
    Loot,       /* everything that hands out items: chests, flowers */
    Poles,      /* the experience poles: where they stand, their bit and their experience; new ones */
    Shrines,    /* the shrines of Kwai: where they stand, their bit; new ones come with their room */
    Npcs,
    Quests,   /* what NPCs ask of players and give for it */
    Dialogue, /* what NPCs answer, the riddles, the switches' notes */
    Recipes,
    Art,    /* the pictures added to the game, and adding new ones */
    Players /* the players of a server's world: not content, changed through the server */
};
inline constexpr int WORKSPACES = 18;

struct WorkspaceInfo {
    Workspace id;
    const char *name;          /* the workspace's name */
    const char *rail;          /* its label on the rail (short, it must fit under the icon) */
    const char *what;          /* what it is for, in the rail's tooltip */
    std::array<Tool, 8> tools; /* the tools it offers, in the order shown */
    int tool_count;
    bool uses_map;     /* false: the middle is a table editor, not the map */
    Layer layer;       /* the layer its brush paints (Terrain: Floor or Fsprite, chosen in its panel) */
    SelectMask mask;   /* the layers and flags a selection takes when the workspace is entered */
    ViewOptions view;  /* the overlays it starts with */
    ItemFamily family; /* the placed items it edits (the item workspaces only) */
    int key;           /* the digit that enters it with Ctrl (0..9), -1 = none */
};

const WorkspaceInfo &workspace_info(Workspace w);
/* the workspace at place i (0..WORKSPACES-1) of the rail and the menu: NPCs stand under Items, the rest in the
   enum's order (which the icons and the glyphs keep) */
Workspace workspace_at(int i);
/* the workspace named `name` (case ignored, a prefix will do), for --workspace */
bool workspace_named(const std::string &name, Workspace &out);
/* whether the workspace offers the tool */
bool workspace_has_tool(Workspace w, Tool t);
/* the tool to have after entering w: the current one if w offers it, else w's first */
Tool workspace_tool(Workspace w, Tool current);
/* the brush layer to have in w: w's own, but Terrain keeps a Floor or Fsprite choice */
Layer workspace_layer(Workspace w, Layer current);
/* the workspaces that paint or select map tiles: a tile selection stays when moving between them */
bool workspace_works_on_tiles(Workspace w);
/* whether the workspace edits placed items (all of one family) */
bool workspace_edits_items(Workspace w);
/* whether an item workspace works on this placed item or template (its family), else the item is edited elsewhere */
bool workspace_takes_item(Workspace w, const TomlTable &item);
/* the digit that enters w with Ctrl (0..9; the keys are told apart from the rail's order so they never move), or -1 */
int workspace_key_digit(Workspace w);
const char *tool_name(Tool t);

#endif
