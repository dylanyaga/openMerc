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
#include <stdio.h>
#include <string.h>
#include "core/common.h"
#include "core/client.h"
#include "gfx/render.h"
#include "game/layout.h"
#include "game/panel_draw.h"
#include "app/client_root.h"

static void draw_info(void)
{
    app().renderer->xputtext(PX(UI_INFO, 4), PY(UI_INFO, 3), 1, "Weapon value   %10d", client().world.pl.weapon);
    app().renderer->xputtext(PX(UI_INFO, 4), PY(UI_INFO, 17), 1, "Armor value    %10d", client().world.pl.armor);
    app().renderer->xputtext(PX(UI_INFO, 4), PY(UI_INFO, 31), 1, "Experience     %10d", client().world.pl.points_tot);
}

static void draw_load(void)
{
    if (client().world.load) {
        app().renderer->xputtext(PX(UI_INFO, 28), PY(UI_INFO, 60 + MAXTS), 1, "%3d%%", client().world.load);
    }
}

const Panel info_panel = {UI_INFO, nullptr, draw_info};
const Panel load_panel = {UI_INFO, nullptr, draw_load, nullptr, false, false, nullptr, nullptr, true};
