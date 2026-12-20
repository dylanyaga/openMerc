/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* "Add a new item": the kind of plain item, its look and name and its settings, then it becomes an item template and
   the next click on the map places one. */
#ifndef STUDIO_ITEM_WIZARD_H
#define STUDIO_ITEM_WIZARD_H

#include <vector>
#include "app/wizard.h"
#include "app/wizard_steps.h"
#include "world/art_library.h"

struct ItemWizard {
    Wizard frame;
    int type = -1; /* index into item_types, -1 = not chosen */
    LookDraft draft;
    std::vector<std::vector<int>> bases; /* each type's, found when the window opens */
    Art next; /* added art the next opening starts with (the Art workspace's "Use it"); first 0 = none */
    Art art;  /* the one this window was opened with */
};

/* draws the window while it is up; on Finish the template is made and armed */
void item_wizard(Editor &ed, const MapData &map, ItemUi &ui, ItemWizard &w);

#endif
