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
#include "game/mouse.h"
#include "app/client_root.h"

static void draw_buttons(void)
{
    int n;
    if (client().world.pl.mode == 2) {
        app().renderer->showbox(PX(UI_BUTTONS, 4), PY(UI_BUTTONS, 54), 45, 12, (unsigned short)(RED));
    } else if (client().world.pl.mode == 1) {
        app().renderer->showbox(PX(UI_BUTTONS, 52), PY(UI_BUTTONS, 54), 45, 12, (unsigned short)(RED));
    } else if (client().world.pl.mode == 0) {
        app().renderer->showbox(PX(UI_BUTTONS, 100), PY(UI_BUTTONS, 54), 45, 12, (unsigned short)(RED));
    }
    if (client().settings.pdata.show_proz) {
        app().renderer->showbox(PX(UI_BUTTONS, 149), PY(UI_BUTTONS, 54), 45, 12, (unsigned short)(RED));
    }
    if (client().settings.pdata.show_names) {
        app().renderer->showbox(PX(UI_BUTTONS, 100), PY(UI_BUTTONS, 69), 45, 12, (unsigned short)(RED));
    }
    if (client().settings.pdata.hide) {
        app().renderer->showbox(PX(UI_BUTTONS, 52), PY(UI_BUTTONS, 69), 45, 12, (unsigned short)(RED));
    }

    // display buttons
    for (n = 0; n < 12; n++) {
        app().renderer->xputtext(PX(UI_BUTTONS, 6 + (n % 4) * 49), PY(UI_BUTTONS, 8 + (n / 4) * 15), 1, "%s",
                                 client().settings.pdata.xbutton[n].name);
    }
}

const Panel buttons_panel = {UI_BUTTONS, mouse_buttonbox, draw_buttons};
