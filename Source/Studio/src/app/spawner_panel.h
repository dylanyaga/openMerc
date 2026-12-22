/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The Spawners workflow's panels: the spawners by kind with what each calls up, and the form of the selected one,
   built from its kind's slots (character templates picked by name, groups, counts, mine wall positions). */
#ifndef STUDIO_SPAWNER_PANEL_H
#define STUDIO_SPAWNER_PANEL_H

#include "app/item_panel.h"
#include "app/kind_family.h"
#include "view/map_view.h"
#include "world/spawners.h"

/* the left panel's list and the "add a new spawner" wizard: see kind_list */
extern const KindFamily SPAWNER_FAMILY;

/* the right panel: the selected spawner */
ItemPanelResult spawner_form(Editor &ed, MapData &map, SpriteStore &store, ItemUi &ui);
/* tags, the line from a huge skull to where its creature appears, the mine walls of the selected skull */
void spawner_overlay(const MapData &map, int selected_item, MapView &view);

#endif
