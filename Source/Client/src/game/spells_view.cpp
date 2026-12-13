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
#include "game/spells.h"
#include "app/client_root.h"

static void draw_spells(void)
{
    int n, k = 0, x, y, per_row, active = 0, left;
    char buf[16];

    if (!client().layout.panels[UI_SPELLS].w) {
        return;
    }
    if (!client().screen.subframe) {
        client().spells.track();
    }
    for (n = 0; n < MAXSPELL; n++) {
        active += client().world.pl.spell[n] != 0; /* (the panel's height: engine.cpp, before the frame) */
    }
    per_row = client().layout.panels[UI_SPELLS].w / 53;
    if (!active) {
        app().renderer->xputtext(client().layout.panels[UI_SPELLS].x + 8, client().layout.panels[UI_SPELLS].y + 16, 3,
                                 (char *)"No spells active.");
        return;
    }
    for (n = 0; n < MAXSPELL; n++) {
        if (!client().world.pl.spell[n]) {
            continue;
        }
        if (k / per_row * 44 + 44 > client().layout.panels[UI_SPELLS].h) {
            break; /* no room for more rows */
        }
        x = client().layout.panels[UI_SPELLS].x + 2 + (k % per_row) * 53;
        y = client().layout.panels[UI_SPELLS].y + 2 + (k / per_row) * 44;
        k++;
        app().renderer->copyspritex(client().world.pl.spell[n], x + 14, y + 2,
                                    15 - min(15, client().world.pl.active[n]));
        /* the sixteenths left */
        app().renderer->fillrect(x + 2, y + 28, 49, 4, 0);
        app().renderer->fillrect(x + 2, y + 28, min(16, max(0, client().world.pl.active[n])) * 49 / 16, 4,
                                 rgb565(6, 40, 31));
        left = client().spells.ticks_left(n);
        if (left >= 0) {
            left = (left + TICKS - 1) / TICKS;
            snprintf(buf, sizeof(buf), "%d:%02d", left / 60, left % 60);
            app().renderer->xputtext(x + (53 - (int)strlen(buf) * 6) / 2, y + 34, 1, (char *)"%s", buf);
        }
    }
}

const Panel spells_panel = {UI_SPELLS, nullptr, draw_spells};
