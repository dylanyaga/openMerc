/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "core/compat.h"
#include "app/app.h"
#include "core/common.h"
#include "core/client.h"
#include "gfx/render.h"
#include "game/layout.h"
#include "game/panel_draw.h"
#include "app/client_root.h"

/* the map as the world is seen, filling its box */
static void draw_minimap(void)
{
    const struct ui_rect &m = client().layout.panels[UI_MINIMAP];
    const cmap &centre = client().world.map[(TILEX / 2) + (TILEY / 2) * MAPX];

    app().renderer->minimap(
            {client().world.xmap, client().world.xmap_version, centre.x, centre.y, client().layout.map_iso_zoom}, m.x,
            m.y, m.w, m.h);
}

const Panel minimap_panel = {UI_MINIMAP, nullptr, draw_minimap};
