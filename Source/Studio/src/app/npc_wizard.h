/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* "Add a new NPC": its role, look and name, how strong it is and what it does, then it becomes a character template
   and the next click on the map puts one there. */
#ifndef STUDIO_NPC_WIZARD_H
#define STUDIO_NPC_WIZARD_H

#include <vector>
#include "app/item_panel.h"
#include "app/wizard.h"
#include "app/wizard_steps.h"
#include "world/art_library.h"

struct NpcWizard {
    Wizard frame;
    int role = -1; /* index into npc_roles, -1 = not chosen */
    int level = 1;
    LookDraft draft;                     /* at the base's own level: the level is applied at the end */
    std::vector<std::vector<int>> bases; /* each role's, found when the window opens */
    const ArtLibrary *library = nullptr; /* its characters are offered too, worn yet or not */
    int next = 0;    /* the picture the next opening starts with (the Art workspace's "Use it"), 0 = none */
    int picture = 0; /* the one this window was opened with */
};

/* draws the window while it is up; on Finish the template is made and armed */
void npc_wizard(Editor &ed, const MapData &map, NpcUi &ui, const SpriteChoice &choice, NpcWizard &w);

#endif
