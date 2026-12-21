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
    for (n = 0; n < MAXSPELL; n++) {
        active += client().world.pl.spell[n] != 0; /* (the panel's height: engine.cpp, before the frame) */
    }
    per_row = client().layout.panels[UI_SPELLS].w / UI_SPELL_W;
    if (!active) {
        app().renderer->xputtext(client().layout.panels[UI_SPELLS].x + 8, client().layout.panels[UI_SPELLS].y + 16, 3,
                                 (char *)"No spells active.");
        return;
    }
    for (n = 0; n < MAXSPELL; n++) {
        if (!client().world.pl.spell[n]) {
            continue;
        }
        if (k / per_row * UI_SPELL_H + UI_SPELL_H > client().layout.panels[UI_SPELLS].h) {
            break; /* no room for more rows */
        }
        x = client().layout.panels[UI_SPELLS].x + (client().layout.panels[UI_SPELLS].w - per_row * UI_SPELL_W) / 2 +
            (k % per_row) * UI_SPELL_W; /* the icons centred in the box */
        y = client().layout.panels[UI_SPELLS].y + 2 + (k / per_row) * UI_SPELL_H;
        k++;
        /* the icon fades as the time runs out, the time stands under it (none for a spell that stays) */
        app().renderer->copyspritex(client().world.pl.spell[n], x + (UI_SPELL_W - 32) / 2, y,
                                    15 - min(15, spell_sixteenths(n)));
        left = spell_ticks_left(n);
        if (left >= 0) {
            spell_time_text(left, buf, sizeof(buf));
            app().renderer->xputtext(x + (UI_SPELL_W - (int)strlen(buf) * 6) / 2, y + 33, 1, (char *)"%s", buf);
        }
    }
}

const Panel spells_panel = {UI_SPELLS, nullptr, draw_spells};
