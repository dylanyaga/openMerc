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
#include "platform/platform.h"
#include "platform/keys.h"
#include "core/common.h"
#include "Common/packet.h"
#include "core/client.h"
#include "game/layout.h"
#include "game/mouse.h"
#include "app/client_root.h"
#include "app/app.h"
#include "platform/sound.h"

/* Update, below the last row: the points put in are sent */
static int mouse_update(int x, int y, int state)
{
    const Layout &l = client().layout;
    const int top = ui_row_top(8 + l.skill_rows);

    if (x <= 109 || x >= 158 + l.stat_wide + l.stat_base || y <= top || y >= top + 12) {
        return 0;
    }
    client().input.hightlight = HL_STATBOX;
    client().input.hightlight_sub = 0;
    if (state == MS_RB_UP) {
        xlog(1, "Make the changes permanent");
    } else if (state == MS_LB_UP) {
        client().stats.send();
    }
    return 1;
}

/* the + and - of each row: one point, ten with Shift, ninety with Ctrl */
static int mouse_raise(int x, int y, int state)
{
    x -= client().layout.stat_base; /* right of the names the columns are the frame's own */
    if (x < 133 || x > 157 || y < 2 || y > ui_row_top(8 + client().layout.skill_rows) - 3) {
        return 0;
    }
    const int row = ui_row_at(y); /* -1 between the sections */

    if (row < 0) {
        return 0;
    }
    const bool up = x < 145;
    const int stat = client().stats.in_row(row, (int)client().screen.skill_pos);

    client().input.hightlight = HL_STATBOX;
    client().input.hightlight_sub = row;
    if (state == MS_RB_UP) {
        xlog(1, "%s %s.", up ? "Raise" : "Lower", StatSheet::name(stat));
    } else if (state == MS_LB_UP) {
        const int keys = held_keys();

        for (int n = keys & HELD_CTRL ? 90 : keys & HELD_SHIFT ? 10 : 1; n > 0; n--) {
            if (up) {
                client().stats.raise(stat);
            } else {
                client().stats.lower(stat);
            }
        }
    }
    return 1;
}

/* the skills' names: a click uses one, a right click explains it and picks it for a user button */
static int mouse_skill(int x, int y, int state)
{
    if (x < 2 || x > 108 || y < 114 || y > ui_row_top(8 + client().layout.skill_rows) - 3) {
        return 0;
    }
    const int row = ui_row_at(y) - 8;

    if (row < 0) {
        return 0;
    }
    const SkillRow &skill = client().stats.skill(row + (int)client().screen.skill_pos);

    client().input.hightlight = HL_STATBOX2;
    client().input.hightlight_sub = row;
    if (state == MS_LB_UP) {
        client().commands.skill(skill.nr, client().input.selected_char);
    } else if (state == MS_RB_UP && client().world.pl.skill[skill.nr][ST_BARE]) {
        xlog(1, "%s", skill.desc);
        client().input.last_skill = skill.nr;
    }
    return 1;
}

int mouse_stats(int x, int y, int state)
{
    const ui_rect &p = client().layout.panels[UI_STATS];

    if (mouse_skill_arrows(x, y, state)) {
        return 1;
    }
    x -= p.x;
    y -= p.y;
    return mouse_update(x, y, state) || mouse_raise(x, y, state) || mouse_skill(x, y, state);
}
