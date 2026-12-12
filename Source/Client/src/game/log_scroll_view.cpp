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
#include "game/log_scroll.h"
#include "app/client_root.h"

static void draw_log_scroll(void)
{
    int x = client().layout.panels[UI_LOGSCROLL].x, y = client().layout.panels[UI_LOGSCROLL].y,
        h = client().layout.panels[UI_LOGSCROLL].h, top = max(0, log_scroll_max());

    if (!client().layout.panels[UI_LOGSCROLL].w || !top) {
        return;
    }
    app().renderer->sprite_rect(1, 205, 182, 15, 14, x, y, 15, h);           /* the track */
    app().renderer->sprite_rect(1, 205, 112, 15, 42, x, y, 15, 42);          /* up: back */
    app().renderer->sprite_rect(1, 205, 210, 15, 42, x, y + h - 42, 15, 42); /* down: forward */
    app().renderer->showbar(x + 2, y + 42 + (h - 84 - 11) * (top - min(client().chat.logstart, top)) / top, 11, 11,
                            (unsigned short)GREEN);
}

const Panel log_scroll_panel = {UI_LOGSCROLL, log_scroll_mouse, draw_log_scroll};
