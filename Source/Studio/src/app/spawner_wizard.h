/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* "Add a new spawner": the type, its look and name, what it spawns and its settings, then it becomes an item
   template and the next click on the map places one. */
#ifndef STUDIO_SPAWNER_WIZARD_H
#define STUDIO_SPAWNER_WIZARD_H

#include "app/item_panel.h"
#include "app/wizard.h"

struct SpawnerWizard {
    Wizard frame;
    int kind = -1;    /* index into spawner_kinds, -1 = not chosen */
    int base = -1;    /* the template it starts from, index into map.item_templates */
    TomlTable fields; /* the new template as it stands */
    char name[40] = {};
    char description[200] = {};
};

/* draws the window while it is up; on Finish the template is made and armed */
void spawner_wizard(Editor &ed, const MapData &map, ItemUi &ui, SpawnerWizard &w);

#endif
