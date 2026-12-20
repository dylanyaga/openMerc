/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* "Add new loot": the kind of item giver, its look and name, what it gives and its settings, then it becomes an item
   template and the next click on the map places one. */
#ifndef STUDIO_LOOT_WIZARD_H
#define STUDIO_LOOT_WIZARD_H

#include "app/wizard.h"
#include "app/wizard_steps.h"

struct LootWizard {
    Wizard frame;
    int kind = -1; /* index into loot_kinds, -1 = not chosen */
    LookDraft draft;
};

/* draws the window while it is up; on Finish the template is made and armed */
void loot_wizard(Editor &ed, const MapData &map, ItemUi &ui, LootWizard &w);

#endif
