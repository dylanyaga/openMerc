/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The windows for placed items: the selected item's fields and the template picker. */
#ifndef STUDIO_ITEM_PANEL_H
#define STUDIO_ITEM_PANEL_H

#include <string>
#include "edit/editor.h"
#include "gfx/sprite_store.h"
#include "world/map_data.h"

struct ItemUi {
    int selected = -1; /* index into map.items */
    int armed = -1;    /* the template (index into map.item_templates) the next click places */
    bool picker_open = false;
    char filter[64] = {};
    TomlTable form; /* the fields being edited */
    TomlTable base; /* what the form was made from: when the item changes under it, the form is made again */
    int form_for = -1;
};

struct ItemPanelResult {
    bool centre = false; /* the camera should go to the item */
    std::string message; /* something to tell the user */
};

/* the selected item's form and its buttons */
ItemPanelResult item_panel(Editor &ed, MapData &map, SpriteStore &store, ItemUi &ui);
/* the list of item templates; a click arms one */
void template_picker(const MapData &map, ItemUi &ui);

#endif
