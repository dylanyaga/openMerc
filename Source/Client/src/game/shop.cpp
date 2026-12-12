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

int mouse_shop(int x, int y, int mode)
{
    int nr;
    int tx, ty;

    if (!client().world.show_shop) {
        return 0;
    }

    x -= client().layout.panels[UI_SHOP].x;
    y -= client().layout.panels[UI_SHOP].y;

    if (x > 279 && x < 296 && y > 0 && y < 14) {
        if (mode == MS_LB_UP) {
            client().world.show_shop = 0;
            client().screen.noshop = QSIZE * 36;
        }
        return 1;
    }

    if (x > 0 && x < 280 && y > 1 && y < 292) {
        tx = x / 35;
        ty = (y - 1) / 35;

        nr = tx + ty * 8;
        if (nr >= MAXSHOP) { /* the grid's last cells and the row below it hold no item (62 slots, 8 wide) */
            return 1;
        }
        if (mode == MS_LB_UP) {
            client().commands.shop(client().world.shop.nr, nr);
        }
        if (mode == MS_RB_UP) {
            client().commands.shop(client().world.shop.nr, nr + MAXSHOP);
        }

        if (client().world.shop.item[nr]) {
            client().input.cursor_type = CT_TAKE;
        } else if (client().world.pl.citem) {
            client().input.cursor_type = CT_DROP;
        }
        client().input.hightlight = HL_SHOP;
        client().input.hightlight_sub = nr;
        return 1;
    }
    return 0;
}
