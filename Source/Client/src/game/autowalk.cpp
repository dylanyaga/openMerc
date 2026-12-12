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
#include "platform/sound.h"
#include "core/common.h"
#include "core/client.h"
#include "game/layout.h"
#include "game/autowalk.h"
#include "app/client_root.h"

int Autowalk::mouse(int x, int y, int state)
{
    int n;

    hover = -1;
    if (!client().layout.panels[UI_AUTOWALK].w || !ui_inside(UI_AUTOWALK, x, y)) {
        return 0;
    }
    x -= client().layout.panels[UI_AUTOWALK].x;
    y -= client().layout.panels[UI_AUTOWALK].y;
    for (n = 0; n < 4; n++) {
        if (x >= ui_walk_square[n].x - 2 && x < ui_walk_square[n].x + ui_walk_square[n].w + 2 &&
            y >= ui_walk_square[n].y - 2 && y < ui_walk_square[n].y + ui_walk_square[n].h + 2) {
            hover = n;
            if (state == MS_LB_UP) {
                client().input.xmove = dir[n];
                app().sound->play("sfx/click.wav", -1000, 0); /* as the other buttons */
            }
        }
    }
    return hover >= 0; /* the rest of the box is the map */
}
