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

/* one row: the name, the base value (what items ask for), the modified one (with what is worn or cast), + where the
   next point can be paid, - where points have been put in, and what the next one costs */
static void draw_row(int stat, int y)
{
    const Layout &l = client().layout;
    const StatSheet &stats = client().stats;
    const int cost = stats.cost(stat);

    y = PY(UI_STATS, y);
    app().renderer->xputtext(PX(UI_STATS, 5), y, 1, "%-16.16s  %3d", StatSheet::name(stat), stats.bare(stat));
    app().renderer->xputtext(PX(UI_STATS, 140), y, 1, "%3d", stats.total(stat));
    if (cost <= stats.points_left()) {
        app().renderer->put_char(PX(UI_STATS, 136 + l.stat_base), y, 1, '+');
    }
    if (stats.raised(stat) > 0) {
        app().renderer->put_char(PX(UI_STATS, 150 + l.stat_base), y, 1, '-');
    }
    if (cost != StatSheet::NEVER) {
        app().renderer->xputtext(PX(UI_STATS, 162 + l.stat_wide + l.stat_base), y, 1, "%7d", cost);
    }
}

static void draw_stats(void)
{
    // scroll bar positions (only where not everything fits)
    if (client().layout.skill_rows < client().layout.skill_count) {
        app().renderer->showbar(
                PX(UI_STATS, 207 + client().layout.stat_wide + client().layout.stat_base),
                PY(UI_STATS, ui_row_top(8) + ui_stats_bar_button() - 1 +
                                     (client().screen.skill_pos * (ui_stats_bar_h() - 2 * ui_stats_bar_button() - 13)) /
                                             (client().layout.skill_count - client().layout.skill_rows)),
                11, 11, COL_GREEN);
    }
    app().renderer->xputtext(PX(UI_STATS, 117), PY(UI_STATS, ui_row_top(8 + client().layout.skill_rows) + 2), 1,
                             "Update");
    /* right-aligned at the table's edge and written in full as far left as the
       box allows (up to just right of "Update"); only a total wider than that
       is shortened ("444.4M") */
    {
        char pts[16];
        int v = client().stats.points_left();
        int right = 204 + client().layout.stat_wide + client().layout.stat_base,
            room = (right - (117 + 6 * 6 + 3)) / 6; /* characters */

        snprintf(pts, sizeof pts, "%d", v);
        if ((int)strlen(pts) > room) {
            snprintf(pts, sizeof pts, "%d.%dM", v / 1000000, v / 100000 % 10);
        }
        app().renderer->xputtext(PX(UI_STATS, right - 6 * (int)strlen(pts)),
                                 PY(UI_STATS, ui_row_top(8 + client().layout.skill_rows) + 2), 1, "%s", pts);
    }

    for (int row = 0; row < STAT_SKILL + client().layout.skill_rows; row++) {
        const int stat = client().stats.in_row(row, (int)client().screen.skill_pos), y = ui_row_top(row) + 2;

        if (stat >= STAT_SKILL && !client().world.pl.skill[stat - STAT_SKILL][ST_BARE]) {
            app().renderer->xputtext(PX(UI_STATS, 5), PY(UI_STATS, y), 1, "unused");
        } else {
            draw_row(stat, y);
        }
    }
}

const Panel stats_panel = {UI_STATS, mouse_stats, draw_stats};
