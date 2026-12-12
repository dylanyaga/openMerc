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
#include "game/panel_draw.h"
#include "game/purse.h"
#include "game/autowalk.h"
#include "game/log_scroll.h"
#include "game/spells.h"

/* the order is the mouse's: the first panel that takes a click gets it */
const Panel *const ui_panels[] = {&load_panel,   &vitals_panel,  &info_panel,     &log_panel,         &character_panel,
                                  &spells_panel, &purse_panel,   &autowalk_panel, &log_scroll_panel,  &inventory_panel,
                                  &shop_panel,   &buttons_panel, &stats_panel,    &purse_dialog_panel};
const int ui_panel_count = sizeof(ui_panels) / sizeof(ui_panels[0]);

const Panel *modal_panel(void)
{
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

int panels_mouse(int x, int y, int state)
{
    for (int n = 0; n < ui_panel_count; n++) {
        const Panel &p = *ui_panels[n];
        if (!p.overlay && p.mouse && p.mouse(x, y, state)) {
            return 1;
        }
    }
    return 0;
}

void draw_panels(int game_started)
{
    for (int n = 0; n < ui_panel_count; n++) {
        const Panel &p = *ui_panels[n];
        if (!p.overlay && (game_started || p.always) && p.is_active()) {
            p.draw();
        }
    }
}
