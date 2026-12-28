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
#include <vector>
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

/* the Menu: what each group of rows is, and every button as a stone box with its label, red inside while it is lit (a
   window that is open, the speed in use, what is hidden) */
static void draw_menu(void)
{
    std::vector<ui_rect> lit;

    for (const MenuHeading &h : menu_headings()) {
        const ui_point at = ui_menu_heading(h.row);

        app().renderer->xputtext(at.x, at.y, 1, "%s", h.text);
    }
    for (int i = 0; i < menu_button_count(); i++) {
        const MenuButton &m = menu_button(i);
        const ui_rect r = ui_menu_cell(m.col, m.row);

        ui_draw_box(r.x, r.y, r.w, r.h);
        label(r, m.label);
        if (m.lit && m.lit(m.nr)) {
            lit.push_back({r.x + 2, r.y + 2, r.w - 4, r.h - 4});
        }
    }
    for (const ui_rect &r : lit) {
        app().renderer->showbox(r.x, r.y, r.w, r.h, COL_RED);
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
const Panel menu_panel = {UI_MENU, mouse_menu, draw_menu, nullptr, false, false, nullptr, nullptr, true};
