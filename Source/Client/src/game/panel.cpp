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
#include "game/panel.h"
#include "game/layout.h"
#include "game/windows.h"
#include "app/client_root.h"
#include "game/panel_draw.h"
#include "game/purse.h"
#include "game/autowalk.h"
#include "game/log_scroll.h"
#include "game/spells.h"
#include "game/quest_log.h"
#include "game/quest_page.h"

/* the order is the mouse's: the first panel that takes a click gets it */
const Panel *const ui_panels[] = {
        &quest_page_panel, &load_panel,    &vitals_panel,    &info_panel,     &log_panel,        &character_panel,
        &spells_panel,     &purse_panel,   &minimap_panel,   &autowalk_panel, &log_scroll_panel, &inventory_panel,
        &shop_panel,       &hotkeys_panel, &quest_log_panel, &menu_panel,     &stats_panel,      &purse_dialog_panel};
const int ui_panel_count = sizeof(ui_panels) / sizeof(ui_panels[0]);

/* when the game is over only the panels that are there always are drawn: the others take no input either */
const Panel *modal_panel(void)
{
    if (client().logout.do_exit) {
        return nullptr;
    }
    for (int n = 0; n < ui_panel_count; n++) {
        if (ui_panels[n]->modal && ui_panels[n]->is_active()) {
            return ui_panels[n];
        }
    }
    return nullptr;
}

void draw_overlays(void)
{
    for (int n = 0; n < ui_panel_count; n++) {
        if (ui_panels[n]->overlay && ui_panels[n]->is_active()) {
            ui_panels[n]->draw();
        }
    }
}

/* the panels that open over the world (the shop) first, then the panels of the window in front at the point: a
   window hides what lies under it */
int panels_mouse(int x, int y, int state)
{
    int front = ui_window_at(x, y);

    client().autowalk.hover = -1; /* the compass lights up only under the pointer */
    for (int n = 0; n < ui_panel_count; n++) {
        const Panel &p = *ui_panels[n];
        int window = ui_window_of(p.id);

        if (!p.overlay && p.mouse && (p.always || !client().logout.do_exit) && (window < 0 || window == front) &&
            p.mouse(x, y, state)) {
            return 1;
        }
    }
    return 0;
}

/* each window from the back: its picture, its panels, its handles; then what opens over the world */
void draw_panels(int game_started)
{
    for (int n = 0; n < UI_WINDOWS; n++) {
        int id = client().layout.stack[n];

        if (client().layout.windows[id].closed) {
            continue;
        }
        if (client().layout.windows[id].minimized) {
            const UiWindow &w = client().layout.windows[id];

            ui_title(w.x, w.y, w.title_w, ui_window_title(id));
            draw_window_handles(id);
            continue;
        }
        ui_draw_window(id);
        for (int k = 0; k < ui_panel_count; k++) {
            const Panel &p = *ui_panels[k];
            if (!p.overlay && ui_window_of(p.id) == id && (game_started || p.always) && p.is_active()) {
                p.draw();
            }
        }
        draw_window_handles(id);
    }
    for (int k = 0; k < ui_panel_count; k++) {
        const Panel &p = *ui_panels[k];
        if (!p.overlay && ui_window_of(p.id) < 0 && (game_started || p.always) && p.is_active()) {
            p.draw();
        }
    }
}
