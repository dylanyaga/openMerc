/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* "Go to": find a place on the map by its tile, or an area, item or NPC by name or number, and centre the map there. */
#ifndef STUDIO_GOTO_PANEL_H
#define STUDIO_GOTO_PANEL_H

#include <string>
#include <vector>
#include "world/map_data.h"
#include "world/place_search.h"

struct GotoUi {
    bool want_open = false; /* set to open the popup on the next frame */
    char query[96] = {};
};

/* the popup; true with `out` filled in when a place was chosen */
bool goto_popup(GotoUi &ui, const MapData &map, GotoHit &out);

#endif
