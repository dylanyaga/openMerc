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

/* a button's text, centred in its box */
static void label(const struct ui_rect &r, const char *text)
{
    app().renderer->xputtext(r.x + (r.w - 6 * (int)strlen(text)) / 2, r.y + 3, 1, "%s", text);
}

/* the Menu: every button drawn as a stone box with its label, red inside while it is on (a window that is open, the
   speed in use, health, names, hide) */
static void draw_menu(void)
{
    const Layout &l = client().layout;
    const int mode = client().world.pl.mode;
    ui_rect lit[16];
    int n = 0;

    for (int i = 0; i < menu_button_count(); i++) {
        const MenuButton &m = menu_button(i);
        const ui_rect r = ui_menu_cell(m.col, m.row);
        const bool on = m.nr >= UI_MENU_WINDOW_NR ? !l.windows[m.nr - UI_MENU_WINDOW_NR].closed
                        : m.nr <= 2               ? mode == 2 - m.nr
                        : m.nr == 3               ? client().settings.pdata.show_proz != 0
                        : m.nr == 5               ? client().settings.pdata.hide != 0
                                                  : m.nr == 6 && client().settings.pdata.show_names != 0;

        ui_draw_box(r.x, r.y, r.w, r.h);
        label(r, m.label);
        if (on) {
            lit[n++] = {r.x + 2, r.y + 2, r.w - 4, r.h - 4};
        }
    }
    for (int k = 0; k < n; k++) {
        app().renderer->showbox(lit[k].x, lit[k].y, lit[k].w, lit[k].h, COL_RED);
    }
}

/* the twelve user buttons, each with the name of its skill or spell (icons later) */
static void draw_hotkeys(void)
{
    for (int n = 0; n < UI_HOTKEY_COUNT; n++) {
        const ui_rect r = ui_hotkey_rect(n);

        ui_draw_navy_box(r.x, r.y, r.w, r.h);
        label(r, client().settings.pdata.xbutton[n].name);
    }
}

const Panel hotkeys_panel = {UI_HOTKEYS, mouse_hotkeys, draw_hotkeys};
const Panel menu_panel = {UI_MENU, mouse_menu, draw_menu};
