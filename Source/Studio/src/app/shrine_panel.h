/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The Shrines workflow's panels: the list of shrines of Kwai on the left, the selected shrine's form on the right, and
   the panel for building a new one (a facing, a name, a plan of the room); while it is armed the room stands on the map
   as ghosts under the cursor. */
#ifndef STUDIO_SHRINE_PANEL_H
#define STUDIO_SHRINE_PANEL_H

#include "app/item_panel.h"
#include "view/map_view.h"
#include "world/shrines.h"

struct ShrineUi {
    char filter[64] = {};
    bool problems_only = false;
    Facing facing = Facing::West;
    char name[96] = "Shrine";
    bool custom_name = false; /* the name was typed: it is not made from the area any more */
    std::string area;         /* the area under the cursor, for the default name (set by the caller each frame) */
    std::string blocked; /* why the room cannot stand on the cursor's tile, empty when it can (set by the caller) */
};

/* the left panel: the shrines on the map, or (with the Place tool) the new shrine's panel */
void shrine_list(Editor &ed, const MapData &map, ItemUi &ui, ShrineUi &state);
/* the right panel: the selected shrine */
ItemPanelResult shrine_form(Editor &ed, MapData &map, SpriteStore &store, ItemUi &ui);
/* a label on every shrine: its bit */
void shrine_overlay(const MapData &map, MapView &view);
/* the room as it would stand with the shrine on (x, y): the ghosts, floors first, then what stands up from the back */
void shrine_ghosts(Facing facing, const ShrineLook &look, int x, int y, MapView &view);

#endif
