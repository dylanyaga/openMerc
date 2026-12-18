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

static void draw_vitals(void)
{
    // display info-texts
    app().renderer->xputtext(PX(UI_VITALS, 5), PY(UI_VITALS, 4), 1, "Hitpoints         %3d %3d", client().world.pl.a_hp,
                             client().world.pl.hp[ST_TOTAL]);
    app().renderer->xputtext(PX(UI_VITALS, 5), PY(UI_VITALS, 18), 1, "Endurance         %3d %3d",
                             client().world.pl.a_end, client().world.pl.end[ST_TOTAL]);
    app().renderer->xputtext(PX(UI_VITALS, 5), PY(UI_VITALS, 32), 1, "Mana              %3d %3d",
                             client().world.pl.a_mana, client().world.pl.mana[ST_TOTAL]);
}

const Panel vitals_panel = {UI_VITALS, nullptr, draw_vitals};
