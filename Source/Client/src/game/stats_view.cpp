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

/* two number columns: the base value (the name's own cell; what items ask
   for) and the modified one (this cell; with what is worn or cast) */
static void mod_cell(int y, int mod)
{
    app().renderer->xputtext(PX(UI_STATS, 140), PY(UI_STATS, y), 1, "%3d", mod);
}

static void mark(int x, int y, char sign)
{
    app().renderer->put_char(x, y, 1, sign);
}

static void draw_stats(void)
{
    int n, m;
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
        int v = client().world.pl.points - client().screen.stat_points_used;
        int right = 204 + client().layout.stat_wide + client().layout.stat_base,
            room = (right - (117 + 6 * 6 + 3)) / 6; /* characters */

        snprintf(pts, sizeof pts, "%d", v);
        if ((int)strlen(pts) > room) {
            snprintf(pts, sizeof pts, "%d.%dM", v / 1000000, v / 100000 % 10);
        }
        app().renderer->xputtext(PX(UI_STATS, right - 6 * (int)strlen(pts)),
                                 PY(UI_STATS, ui_row_top(8 + client().layout.skill_rows) + 2), 1, "%s", pts);
    }

    for (n = 0; n < MAXATTRIB; n++) {
        app().renderer->xputtext(PX(UI_STATS, 5), PY(UI_STATS, 4 + n * 14), 1, "%-16.16s  %3d", attrib_name[n],
                                 client().world.pl.attrib[n][ST_BARE] + client().screen.stat_raised[n]);
        mod_cell(4 + n * 14, client().world.pl.attrib[n][ST_TOTAL] + client().screen.stat_raised[n]);
        if (attrib_needed(n, client().world.pl.attrib[n][ST_BARE] + client().screen.stat_raised[n]) <=
            client().world.pl.points - client().screen.stat_points_used) {
            mark(PX(UI_STATS, 136 + client().layout.stat_base), PY(UI_STATS, 4 + n * 14), '+');
        }
        if (client().screen.stat_raised[n] > 0) {
            mark(PX(UI_STATS, 150 + client().layout.stat_base), PY(UI_STATS, 4 + n * 14), '-');
        }
        if (attrib_needed(n, client().world.pl.attrib[n][ST_BARE] + client().screen.stat_raised[n]) != HIGH_VAL) {
            app().renderer->xputtext(
                    PX(UI_STATS, 162 + client().layout.stat_wide + client().layout.stat_base), PY(UI_STATS, 4 + n * 14),
                    1, "%7d", attrib_needed(n, client().world.pl.attrib[n][ST_BARE] + client().screen.stat_raised[n]));
        }
    }

    app().renderer->xputtext(PX(UI_STATS, 5), PY(UI_STATS, 74), 1, "Hitpoints         %3d",
                             client().world.pl.hp[ST_BARE] + client().screen.stat_raised[5]);
    mod_cell(74, client().world.pl.hp[ST_TOTAL] + client().screen.stat_raised[5]);
    if (hp_needed(client().world.pl.hp[ST_BARE] + client().screen.stat_raised[5]) <=
        client().world.pl.points - client().screen.stat_points_used) {
        mark(PX(UI_STATS, 136 + client().layout.stat_base), PY(UI_STATS, 74), '+');
    }
    if (client().screen.stat_raised[5] > 0) {
        mark(PX(UI_STATS, 150 + client().layout.stat_base), PY(UI_STATS, 74), '-');
    }
    if (hp_needed(client().world.pl.hp[ST_BARE] + client().screen.stat_raised[5]) != HIGH_VAL) {
        app().renderer->xputtext(PX(UI_STATS, 162 + client().layout.stat_wide + client().layout.stat_base),
                                 PY(UI_STATS, 74), 1, "%7d",
                                 hp_needed(client().world.pl.hp[ST_BARE] + client().screen.stat_raised[5]));
    }

    app().renderer->xputtext(PX(UI_STATS, 5), PY(UI_STATS, 88), 1, "Endurance         %3d",
                             client().world.pl.end[ST_BARE] + client().screen.stat_raised[6]);
    mod_cell(88, client().world.pl.end[ST_TOTAL] + client().screen.stat_raised[6]);
    if (end_needed(client().world.pl.end[ST_BARE] + client().screen.stat_raised[6]) <=
        client().world.pl.points - client().screen.stat_points_used) {
        mark(PX(UI_STATS, 136 + client().layout.stat_base), PY(UI_STATS, 88), '+');
    }
    if (client().screen.stat_raised[6] > 0) {
        mark(PX(UI_STATS, 150 + client().layout.stat_base), PY(UI_STATS, 88), '-');
    }
    if (end_needed(client().world.pl.end[ST_BARE] + client().screen.stat_raised[6]) != HIGH_VAL) {
        app().renderer->xputtext(PX(UI_STATS, 162 + client().layout.stat_wide + client().layout.stat_base),
                                 PY(UI_STATS, 88), 1, "%7d",
                                 end_needed(client().world.pl.end[ST_BARE] + client().screen.stat_raised[6]));
    }

    app().renderer->xputtext(PX(UI_STATS, 5), PY(UI_STATS, 102), 1, "Mana              %3d",
                             client().world.pl.mana[ST_BARE] + client().screen.stat_raised[7]);
    mod_cell(102, client().world.pl.mana[ST_TOTAL] + client().screen.stat_raised[7]);
    if (mana_needed(client().world.pl.mana[ST_BARE] + client().screen.stat_raised[7]) <=
        client().world.pl.points - client().screen.stat_points_used) {
        mark(PX(UI_STATS, 136 + client().layout.stat_base), PY(UI_STATS, 102), '+');
    }
    if (client().screen.stat_raised[7] > 0) {
        mark(PX(UI_STATS, 150 + client().layout.stat_base), PY(UI_STATS, 102), '-');
    }
    if (mana_needed(client().world.pl.mana[ST_BARE] + client().screen.stat_raised[7]) != HIGH_VAL) {
        app().renderer->xputtext(PX(UI_STATS, 162 + client().layout.stat_wide + client().layout.stat_base),
                                 PY(UI_STATS, 102), 1, "%7d",
                                 mana_needed(client().world.pl.mana[ST_BARE] + client().screen.stat_raised[7]));
    }

    for (n = 0; n < client().layout.skill_rows; n++) {
        m = sorted_skill(n + client().screen.skill_pos).nr;
        if (!client().world.pl.skill[m][ST_BARE]) {
            app().renderer->xputtext(PX(UI_STATS, 5), PY(UI_STATS, ui_row_top(8 + n) + 2), 1, "unused");
            continue;
        }
        app().renderer->xputtext(PX(UI_STATS, 5), PY(UI_STATS, ui_row_top(8 + n) + 2), 1, "%-16.16s  %3d",
                                 sorted_skill(n + client().screen.skill_pos).name,
                                 client().world.pl.skill[m][ST_BARE] +
                                         client().screen.stat_raised[n + 8 + client().screen.skill_pos]);
        mod_cell(ui_row_top(8 + n) + 2,
                 client().world.pl.skill[m][ST_TOTAL] + client().screen.stat_raised[n + 8 + client().screen.skill_pos]);
        if (skill_needed(m, client().world.pl.skill[m][ST_BARE] +
                                    client().screen.stat_raised[n + 8 + client().screen.skill_pos]) <=
            client().world.pl.points - client().screen.stat_points_used) {
            mark(PX(UI_STATS, 136 + client().layout.stat_base), PY(UI_STATS, ui_row_top(8 + n) + 2), '+');
        }
        if (client().screen.stat_raised[n + 8 + client().screen.skill_pos] > 0) {
            mark(PX(UI_STATS, 150 + client().layout.stat_base), PY(UI_STATS, ui_row_top(8 + n) + 2), '-');
        }
        if (skill_needed(m, client().world.pl.skill[m][ST_BARE] +
                                    client().screen.stat_raised[n + 8 + client().screen.skill_pos]) != HIGH_VAL) {
            app().renderer->xputtext(
                    PX(UI_STATS, 162 + client().layout.stat_wide + client().layout.stat_base),
                    PY(UI_STATS, ui_row_top(8 + n) + 2), 1, "%7d",
                    skill_needed(m, client().world.pl.skill[m][ST_BARE] +
                                            client().screen.stat_raised[n + 8 + client().screen.skill_pos]));
        }
    }
}

const Panel stats_panel = {UI_STATS, mouse_stats, draw_stats};
