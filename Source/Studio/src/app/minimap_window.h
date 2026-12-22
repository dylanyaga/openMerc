/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
/* The minimap over the map's lower right corner: the whole map with a yellow box round what the main view shows; a click
   or a drag goes there. Drawn as the map is stored (x across, y down: "grid") or as the main view draws it (a diamond:
   "isometric"), zoomed 1, 2, 4 or 8 times round the camera with its buttons or the wheel. */
#ifndef STUDIO_MINIMAP_WINDOW_H
#define STUDIO_MINIMAP_WINDOW_H

#include "view/map_view.h"

struct MinimapWindow {
    bool shown = true;
    double zoom = 1; /* 1, 2, 4 or 8 */
    bool iso = false;

    /* `area` is the part of the window the map fills */
    void draw(MapView &view, const SDL_FRect &area);

  private:
    void buttons();
};

#endif
