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

int _mouse_statbox(int x, int y, int state)
{
    int n, m;

    x -= client().layout.panels[UI_STATS].x;
    y -= client().layout.panels[UI_STATS].y;
    x -= client().layout.stat_base; /* right of the names the columns are the frame's own */

    // update:
    if (x > 109 - client().layout.stat_base && y > ui_row_top(8 + client().layout.skill_rows) &&
        x < 158 + client().layout.stat_wide && y < ui_row_top(8 + client().layout.skill_rows) + 12) {
        client().input.hightlight = HL_STATBOX;
        client().input.hightlight_sub = 0;
        if (state == MS_RB_UP) {
            xlog(1, "Make the changes permanent");
        }
        if (state != MS_LB_UP) {
            return 1;
        }

        client().screen.stat_points_used = 0;

        for (n = 0; n < 108; n++) {
            if (client().screen.stat_raised[n]) {
                if (n > 7) {
                    m = sorted_skill(n - 8).nr + 8;
                } else {
                    m = n;
                }
                client().commands.stat(m, client().screen.stat_raised[n]);
            }
            client().screen.stat_raised[n] = 0;
        }
        return 1;
    }

    if (x < 133) {
        return 0;
    }
    if (x > 157) {
        return 0;
    }
    if (y < 2) {
        return 0;
    }
    if (y > ui_row_top(8 + client().layout.skill_rows) - 3) {
        return 0;
    }

    n = ui_row_at(y); /* -1 between the sections */
    if (n < 0) {
        return 0;
    }

    client().input.hightlight = HL_STATBOX;
    client().input.hightlight_sub = n;

    if (x < 145) // raise
    {
        if (state == MS_RB_UP) {
            if (n < 5) {
                xlog(1, "Raise %s.", at_name[n]);
            } else if (n == 5) {
                xlog(1, "Raise Hitpoints.");
            } else if (n == 6) {
                xlog(1, "Raise Endurance.");
            } else if (n == 7) {
                xlog(1, "Raise Mana.");
            } else {
                xlog(1, "Raise %s.", sorted_skill(n - 8 + client().screen.skill_pos).name);
            }
            return 1;
        }
        if (state != MS_LB_UP) {
            return 1;
        }

        if (n < 5) {
            if (attrib_needed(n, client().world.pl.attrib[n][ST_BARE] + client().screen.stat_raised[n]) >
                client().world.pl.points - client().screen.stat_points_used) {
                return 1;
            }
            client().screen.stat_points_used +=
                    attrib_needed(n, client().world.pl.attrib[n][ST_BARE] + client().screen.stat_raised[n]);
            client().screen.stat_raised[n]++;
            return 1;
        } else if (n == 5) {
            if (hp_needed(client().world.pl.hp[ST_BARE] + client().screen.stat_raised[n]) >
                client().world.pl.points - client().screen.stat_points_used) {
                return 1;
            }
            client().screen.stat_points_used +=
                    hp_needed(client().world.pl.hp[ST_BARE] + client().screen.stat_raised[n]);
            client().screen.stat_raised[n]++;
            return 1;
        } else if (n == 6) {
            if (end_needed(client().world.pl.end[ST_BARE] + client().screen.stat_raised[n]) >
                client().world.pl.points - client().screen.stat_points_used) {
                return 1;
            }
            client().screen.stat_points_used +=
                    end_needed(client().world.pl.end[ST_BARE] + client().screen.stat_raised[n]);
            client().screen.stat_raised[n]++;
            return 1;
        } else if (n == 7) {
            if (mana_needed(client().world.pl.mana[ST_BARE] + client().screen.stat_raised[n]) >
                client().world.pl.points - client().screen.stat_points_used) {
                return 1;
            }
            client().screen.stat_points_used +=
                    mana_needed(client().world.pl.mana[ST_BARE] + client().screen.stat_raised[n]);
            client().screen.stat_raised[n]++;
            return 1;
        } else {
            m = sorted_skill(n - 8 + client().screen.skill_pos).nr;
            if (skill_needed(m, client().world.pl.skill[m][ST_BARE] +
                                        client().screen.stat_raised[n + client().screen.skill_pos]) >
                client().world.pl.points - client().screen.stat_points_used) {
                return 1;
            }
            client().screen.stat_points_used +=
                    skill_needed(m, client().world.pl.skill[m][ST_BARE] +
                                            client().screen.stat_raised[n + client().screen.skill_pos]);
            client().screen.stat_raised[n + client().screen.skill_pos]++;
            return 1;
        }
    } else // lower
    {
        if (state == MS_RB_UP) {
            if (n < 5) {
                xlog(1, "Lower %s.", at_name[n]);
            } else if (n == 5) {
                xlog(1, "Lower Hitpoints.");
            } else if (n == 6) {
                xlog(1, "Lower Endurance.");
            } else if (n == 7) {
                xlog(1, "Lower Mana.");
            } else {
                xlog(1, "Lower %s.", sorted_skill(n - 8 + client().screen.skill_pos).name);
            }
            return 1;
        }
        if (state != MS_LB_UP) {
            return 1;
        }

        if (n < 5) {
            if (!client().screen.stat_raised[n]) {
                return 1;
            }
            client().screen.stat_raised[n]--;
            client().screen.stat_points_used -=
                    attrib_needed(n, client().world.pl.attrib[n][ST_BARE] + client().screen.stat_raised[n]);
            return 1;
        } else if (n == 5) {
            if (!client().screen.stat_raised[n]) {
                return 1;
            }
            client().screen.stat_raised[n]--;
            client().screen.stat_points_used -=
                    hp_needed(client().world.pl.hp[ST_BARE] + client().screen.stat_raised[n]);
            return 1;
        } else if (n == 6) {
            if (!client().screen.stat_raised[n]) {
                return 1;
            }
            client().screen.stat_raised[n]--;
            client().screen.stat_points_used -=
                    end_needed(client().world.pl.end[ST_BARE] + client().screen.stat_raised[n]);
            return 1;
        } else if (n == 7) {
            if (!client().screen.stat_raised[n]) {
                return 1;
            }
            client().screen.stat_raised[n]--;
            client().screen.stat_points_used -=
                    mana_needed(client().world.pl.mana[ST_BARE] + client().screen.stat_raised[n]);
            return 1;
        } else {
            if (!client().screen.stat_raised[n + client().screen.skill_pos]) {
                return 1;
            }
            m = sorted_skill(n - 8 + client().screen.skill_pos).nr;
            client().screen.stat_raised[n + client().screen.skill_pos]--;
            client().screen.stat_points_used -=
                    skill_needed(m, client().world.pl.skill[m][ST_BARE] +
                                            client().screen.stat_raised[n + client().screen.skill_pos]);
            return 1;
        }
    }
}

int mouse_statbox(int x, int y, int state)
{
    int n, m, keys, ret;

    keys = 0;
    if (app().platform->key_down(VK_SHIFT)) {
        keys |= 1;
    }
    if (app().platform->key_down(VK_CONTROL)) {
        keys |= 2;
    }

    if (state == MS_LB_UP) {
        if (keys & 2) {
            m = 90;
        } else if (keys & 1) {
            m = 10;
        } else {
            m = 1;
        }
    } else {
        m = 1;
    }

    for (n = 0; n < m; n++) {
        ret = _mouse_statbox(x, y, state);
    }

    return ret;
}

int mouse_statbox2(int x, int y, int state)
{
    int n;

    x -= client().layout.panels[UI_STATS].x;
    y -= client().layout.panels[UI_STATS].y;

    if (x < 2) {
        return 0;
    }
    if (x > 108) {
        return 0;
    }
    if (y < 114) {
        return 0;
    }
    if (y > ui_row_top(8 + client().layout.skill_rows) - 3) {
        return 0;
    }

    n = ui_row_at(y) - 8;
    if (n < 0) {
        return 0;
    }

    client().input.hightlight = HL_STATBOX2;
    client().input.hightlight_sub = n;

    if (state == MS_RB_UP) {
        if (client().world.pl.skill[sorted_skill(n + client().screen.skill_pos).nr][ST_BARE]) {
            xlog(1, "%s", sorted_skill(n + client().screen.skill_pos).desc);
            client().input.last_skill = n + client().screen.skill_pos;
        }
    } else if (state == MS_LB_UP) {
        /* the last field is the spell level of the original's level picker,
           which it had disabled: always 1 */
        client().commands.skill(sorted_skill(n + client().screen.skill_pos).nr, client().input.selected_char, 1);
    }
    return 1;
}

int mouse_stats(int x, int y, int state)
{
    if (mouse_skill_arrows(x, y, state)) {
        return 1;
    }
    if (mouse_statbox(x, y, state)) {
        return 1;
    }
    return mouse_statbox2(x, y, state);
}
