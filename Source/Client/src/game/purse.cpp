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
#include "core/common.h"
#include "core/client.h"
#include "Common/packet.h"
#include "game/layout.h"
#include "game/purse.h"
#include "app/client_root.h"

bool Purse::in_part(int p, int x, int y) const
{
    x -= client().layout.panels[UI_DIALOG].x + parts[p].x;
    y -= client().layout.panels[UI_DIALOG].y + parts[p].y;
    return x >= 0 && y >= 0 && x < parts[p].w && y < parts[p].h;
}

/* ---- the table ---- */

int Purse::mouse(int x, int y, int state)
{
    if (!client().layout.panels[UI_PURSE].w || !ui_inside(UI_PURSE, x, y)) {
        return 0;
    }
    if (client().world.pl.citem) { /* the cursor already holds something (the money just taken): no window */
        return 1;
    }
    client().input.cursor_type = CT_TAKE;
    if (state == MS_LB_UP) {
        open = true;
        gold = silver = 0;
        /* the pile clicked: gold first (left, or the top row) */
        if (client().layout.panels[UI_PURSE].w > 2 * client().layout.panels[UI_PURSE].h) {
            focus = (x - client().layout.panels[UI_PURSE].x) < client().layout.panels[UI_PURSE].w / 2 ? F_GOLD
                                                                                                      : F_SILVER;
        } else {
            focus = (y - client().layout.panels[UI_PURSE].y) < 30 ? F_GOLD : F_SILVER;
        }
    }
    return 1;
}

/* ---- the window ---- */

/* never more than the character has */
void Purse::clamp()
{
    if (gold > client().world.pl.gold / 100) {
        gold = client().world.pl.gold / 100;
    }
    if (silver > 99) {
        silver = 99;
    }
    if (gold * 100 + silver > client().world.pl.gold) {
        silver = client().world.pl.gold - gold * 100;
    }
}

void Purse::take()
{
    int amount = gold * 100 + silver;

    if (amount > 0 && amount <= client().world.pl.gold && !client().world.pl.citem) {
        client().commands.inv(InvAction::TakeMoney, amount,
                              client().input.selected_char); /* the money goes onto the cursor */
        open = false;
    }
}

void Purse::dialog_mouse(int x, int y, int state)
{
    hover = -1;
    for (int p = 0; p < PARTS; p++) {
        if (in_part(p, x, y)) {
            if (p >= B_TAKE) {
                hover = p;
            }
            if (state == MS_LB_UP) {
                if (p == B_TAKE) {
                    take();
                } else if (p == B_CANCEL) {
                    open = false;
                } else {
                    focus = p;
                }
            }
        }
    }
}

void Purse::character(int c)
{
    int *v = focus == F_GOLD ? &gold : &silver;

    if (c == 13) {
        take();
    } else if (c >= '0' && c <= '9' && *v < 10000000) {
        *v = *v * 10 + (c - '0');
        clamp();
    }
}

void Purse::key(int vk)
{
    int *v = focus == F_GOLD ? &gold : &silver;

    if (vk == 27) { /* Esc */
        open = false;
    } else if (vk == 9) { /* Tab */
        focus = 1 - focus;
    } else if (vk == 8) { /* Backspace */
        *v /= 10;
    }
}
