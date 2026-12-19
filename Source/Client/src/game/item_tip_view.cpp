/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/*
 * Draws the item tooltip's box (game/item_tip.h).
 */
#include "core/compat.h"

#include "core/common.h"
#include "game/item_tip.h"
#include "game/layout.h"
#include "app/client_root.h"
#include "app/app.h"
#include "platform/platform.h"
#include "gfx/render.h"

void draw_item_tip(void)
{
    const TipText *text = client().item_tip.shown(app().platform->ticks_ms());

    if (!text || !client().layout.canvas_w) {
        return;
    }
    TipLayout box =
            tip_layout(*text, client().input.mx, client().input.my, client().layout.canvas_w, client().layout.canvas_h);

    app().renderer->fillrect(box.x, box.y, box.w, box.h, rgb(14, 16, 32));
    app().renderer->showbox(box.x, box.y, box.w, box.h, rgb(120, 130, 170));
    for (const TipOp &op : box.ops) {
        app().renderer->puttext(op.x, op.y, op.font, op.text.c_str());
    }
}
