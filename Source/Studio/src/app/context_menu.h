/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The right-click menu on the map: what it offers depends on what lies under the cursor (an item, an NPC, an area,
   the tile itself) and on the workspace. */
#ifndef STUDIO_CONTEXT_MENU_H
#define STUDIO_CONTEXT_MENU_H

#include <optional>
#include <string>
#include "app/panels.h"
#include "app/workspace.h"

/* what was under the cursor when the menu was opened */
struct MapMenu {
    int x = -1, y = -1;
    int item = -1, npc = -1, area = -1;
};

/* what is under the tile (x, y) */
MapMenu map_menu_at(const MapData &map, int x, int y);
/* where a choice in the menu sends the user: a workspace, the things that go with them (only the kind that workspace
   edits), and for the Terrain Builder the tab and sprite to have in the brush */
struct MenuJump {
    std::optional<Workspace> go;
    Selection route;        /* the items or NPCs the target workspace gets as its selection */
    int terrain_tab = -1;   /* the Terrain Builder's tab: 0 floors, 1 fsprite, 2 decorations */
    int terrain_sprite = 0; /* the brush sprite there */
};

/* draws the popup `id` if it is open; `jump` is set when a choice wants another workspace; returns what to say */
std::string map_menu(const char *id, const MapMenu &m, Editor &ed, MapData &map, Workspace ws, ItemUi &items,
                     NpcUi &npcs, SelectUi &sel, AreaUi &areas, MenuJump &jump);

#endif
