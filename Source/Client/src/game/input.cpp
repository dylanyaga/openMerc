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

#include "game/panel.h"
#include "game/panel_draw.h"
#include "game/windows.h"

void mouse(int x, int y, int state)
{
    if (!app().init_done) {
        return;
    }

    client().input.hightlight = 0;
    client().input.cursor_type = CT_NONE;

    client().input.mouse_x = x;
    client().input.mouse_y = y;
    if (const Panel *modal = modal_panel()) { /* an open window takes the mouse until closed */
        modal->mouse(x, y, state);
        return;
    }
    if (windows_mouse(x, y, state)) {
        ;
    } else if (panels_mouse(x, y, state)) {
        ;
    } else if (!ui_over_panel(x, y)) {
        mouse_mapbox(x, y, state);
    }
}
