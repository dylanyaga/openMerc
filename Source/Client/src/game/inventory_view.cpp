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
#include "gfx/fx_bits.h"
#include "gfx/render.h"
#include "game/layout.h"
#include "game/panel_draw.h"
#include "game/mouse.h"
#include "app/client_root.h"

static void draw_inventory(void)
{
    const Layout &l = client().layout;
    const InputState &in = client().input;
    const int shown = l.inv_cols * l.inv_rows, first = (int)client().screen.inv_pos;

    for (int n = 0; n < shown && first + n < UI_INV_SLOTS; n++) {
        const int slot = first + n;
        const bool lit = in.hightlight == HL_BACKPACK && in.hightlight_sub == slot;

        if (client().world.pl.item[slot]) {
            app().renderer->icon(client().world.pl.item[slot], PX(UI_INV, 1 + n % l.inv_cols * UI_SLOT),
                                 PY(UI_INV, 2 + n / l.inv_cols * UI_SLOT), lit ? FX_LIT : 0);
        }
    }

    /* where the list stands: a slider between the scroll bar's arrows (two rows have room for the arrows alone) */
    const ui_rect bar = ui_backpack_bar();
    const int track = bar.h - 2 * UI_BACKPACK_BUTTON - 11;

    if (bar.w && track > 0) {
        app().renderer->showbar(bar.x + 2, bar.y + UI_BACKPACK_BUTTON + first * track / (UI_INV_SLOTS - shown), 11, 11,
                                COL_GREEN);
    }
}

const Panel inventory_panel = {UI_INV, mouse_inventory, draw_inventory};
