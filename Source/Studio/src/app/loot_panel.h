/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The Loot workflow's panels: the item givers by kind with what each can give, and the form of the selected one, built
   from its kind (one item, a list to pick from, gold), with every prize and its chance. */
#ifndef STUDIO_LOOT_PANEL_H
#define STUDIO_LOOT_PANEL_H

#include "app/item_panel.h"
#include "app/loot_wizard.h"
#include "view/map_view.h"
#include "world/loot.h"

struct LootUi {
    bool problems_only = false;
    int picking_slot = -1; /* a mine wall slot whose tile the next click on the map sets, -1 = none */
    LootWizard wizard;
};

/* the widgets for what a loot item gives, and for what else its kind needs, for the selected one and for the wizard.
   True: a field changed */
bool loot_give_fields(const MapData &map, const LootKind &kind, TomlTable &fields);
bool loot_option_fields(const MapData &map, const LootKind &kind, TomlTable &fields);

/* the left panel: the templates, or the item givers on the map by kind */
void loot_list(Editor &ed, const MapData &map, ItemUi &ui, LootUi &loot);
/* the right panel: the selected item giver */
ItemPanelResult loot_form(Editor &ed, MapData &map, SpriteStore &store, ItemUi &ui, LootUi &loot);
/* tags for the rare givers, the mine walls of the selected one */
void loot_overlay(const MapData &map, int selected_item, MapView &view);

#endif
