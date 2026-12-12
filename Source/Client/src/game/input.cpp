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
    if (panels_mouse(x, y, state)) {
        ;
    } else if (!ui_over_panel(x, y)) {
        mouse_mapbox(x, y, state);
    }
}
