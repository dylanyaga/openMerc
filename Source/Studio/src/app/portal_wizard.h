/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* "Add a new portal": the recipe, and for each end an existing portal template or a new one with a look of its own.
   Finishing arms the guided creation: one click places a one-way portal, two clicks a pair. */
#ifndef STUDIO_PORTAL_WIZARD_H
#define STUDIO_PORTAL_WIZARD_H

#include "app/item_panel.h"
#include "app/wizard.h"
#include "app/wizard_steps.h"

struct PortalUi;

/* one end as the wizard has it */
struct PortalEnd {
    int tmpl = -1;         /* the template, index into map.item_templates */
    bool new_look = false; /* a new template is made from it */
    LookDraft draft;
};

struct PortalWizard {
    Wizard frame;
    int recipe = 0;
    PortalEnd a, b;
};

/* draws the window while it is up; on Finish the templates asked for are made and the Place tool is armed */
void portal_wizard(Editor &ed, const MapData &map, ItemUi &ui, PortalUi &portals, PortalWizard &w);

#endif
