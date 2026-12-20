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
#include "app/spawner_wizard.h"
#include "view/map_view.h"
#include "world/spawners.h"

struct SpawnerUi {
    bool problems_only = false;
    int picking_slot = -1; /* a mine wall slot (3..9) whose tile the next click on the map sets, -1 = none */
    SpawnerWizard wizard;
};

/* a spawner's slot widgets, for the selected spawner and for the wizard: what appears, and the rest. True: a
   field changed */
bool spawner_spawn_fields(const MapData &map, const SpawnerKind &kind, TomlTable &fields);
bool spawner_option_fields(const MapData &map, const SpawnerKind &kind, TomlTable &fields, bool runtime);

/* the left panel: the templates, or the spawners on the map by kind */
void spawner_list(Editor &ed, const MapData &map, ItemUi &ui, SpawnerUi &spawners);
/* the right panel: the selected spawner */
ItemPanelResult spawner_form(Editor &ed, MapData &map, SpriteStore &store, ItemUi &ui, SpawnerUi &spawners);
/* tags, the line from a huge skull to where its creature appears, the mine walls of the selected skull */
void spawner_overlay(const MapData &map, int selected_item, MapView &view);

#endif
