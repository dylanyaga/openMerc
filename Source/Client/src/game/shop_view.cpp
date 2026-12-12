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

static void draw_shop(void)
{
    int n;
    if (!client().world.show_shop) {
        return;
    }
    app().renderer->copyspritex(92, PX(UI_SHOP, 0), PY(UI_SHOP, 0), 0);
    for (n = 0; n < MAXSHOP; n++) {
        if (!client().world.shop.item[n]) {
            continue;
        }
        if (client().input.hightlight == HL_SHOP && client().input.hightlight_sub == n) {
            app().renderer->copyspritex(client().world.shop.item[n], PX(UI_SHOP, 2 + (n % 8) * 35),
                                        PY(UI_SHOP, 2 + (n / 8) * 35), 16);
            if (client().world.shop.price[n]) {
                app().renderer->xputtext(PX(UI_SHOP, 5), PY(UI_SHOP, 289), 1, "Sell: %dG %dS",
                                         client().world.shop.price[n] / 100, client().world.shop.price[n] % 100);
            }
        } else {
            app().renderer->copyspritex(client().world.shop.item[n], PX(UI_SHOP, 2 + (n % 8) * 35),
                                        PY(UI_SHOP, 2 + (n / 8) * 35), 0);
        }
    }
    if (client().world.pl.citem && client().world.shop.pl_price) {
        app().renderer->xputtext(PX(UI_SHOP, 5), PY(UI_SHOP, 299), 1, "Buy:  %dG %dS",
                                 client().world.shop.pl_price / 100, client().world.shop.pl_price % 100);
    }
}

const Panel shop_panel = {UI_SHOP, mouse_shop, draw_shop};
