/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The Poles workflow's panels: the list of experience poles on the left (filter, problems, a click goes to one), the
   selected pole's form on the right (its experience, name and bit), and the panel for making a new one. */
#ifndef STUDIO_POLE_PANEL_H
#define STUDIO_POLE_PANEL_H

#include "app/item_panel.h"
#include "view/map_view.h"

struct PoleUi {
    char filter[64] = {};
    bool problems_only = false;
    int exp = 5000; /* the average experience of a new pole */
};

/* the left panel: the poles on the map, or (with the Place tool) the new pole's panel */
void pole_list(Editor &ed, const MapData &map, ItemUi &ui, PoleUi &state);
/* the right panel: the selected pole */
ItemPanelResult pole_form(Editor &ed, MapData &map, SpriteStore &store, ItemUi &ui, PoleUi &state);
/* a short label on every pole: its experience */
void pole_overlay(const MapData &map, MapView &view);

#endif
