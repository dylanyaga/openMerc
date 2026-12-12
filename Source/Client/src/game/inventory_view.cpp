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

static void draw_inventory(void)
{
    int n;
    // inventory
    for (n = 0; n < client().layout.inv_cols * client().layout.inv_rows; n++) {
        if (client().world.pl.item[n + client().screen.inv_pos]) {
            if (client().input.hightlight == HL_BACKPACK &&
                client().input.hightlight_sub == n + (signed)client().screen.inv_pos) {
                app().renderer->copyspritex(client().world.pl.item[n + client().screen.inv_pos],
                                            PX(UI_INV, 1 + (n % client().layout.inv_cols) * 35),
                                            PY(UI_INV, 2 + (n / client().layout.inv_cols) * 35), 16);
            } else {
                app().renderer->copyspritex(client().world.pl.item[n + client().screen.inv_pos],
                                            PX(UI_INV, 1 + (n % client().layout.inv_cols) * 35),
                                            PY(UI_INV, 2 + (n / client().layout.inv_cols) * 35), 0);
            }
        }
    }

    if (client().layout.inv_cols * client().layout.inv_rows < UI_INV_SLOTS) {
        app().renderer->showbar(
                PX(UI_INV, client().layout.inv_cols * 35 + 1),
                PY(UI_INV, 36 + (client().screen.inv_pos * (client().layout.inv_rows * 35 - 81)) /
                                           (UI_INV_SLOTS - client().layout.inv_cols * client().layout.inv_rows)),
                11, 11, (unsigned short)GREEN);
    }
}

const Panel inventory_panel = {UI_INV, mouse_inventory, draw_inventory};
