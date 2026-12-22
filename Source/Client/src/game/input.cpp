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

int held_keys(void)
{
    Platform &os = *app().platform;

    return (os.key_down(VK_SHIFT) ? HELD_SHIFT : 0) | (os.key_down(VK_CONTROL) ? HELD_CTRL : 0) |
           (os.key_down(VK_MENU) ? HELD_ALT : 0);
}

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
    if (state == MS_LB_DOWN || state == MS_RB_DOWN) {
        client().input.ui_press = ui_over_panel(x, y) != 0;
    }
    const bool released = state == MS_LB_UP || state == MS_RB_UP;
    const bool pressed_on_ui = client().input.ui_press;

    if (released) {
        client().input.ui_press = false;
    }
    if (windows_mouse(x, y, state)) {
        ;
    } else if (panels_mouse(x, y, state)) {
        ;
    } else if (!ui_over_panel(x, y) && !(released && pressed_on_ui)) {
        /* a press that began on a window or panel is theirs to the end: a button that closes or moves its window
           lets the release land on the world, which must not walk */
        mouse_mapbox(x, y, state);
    }
}
