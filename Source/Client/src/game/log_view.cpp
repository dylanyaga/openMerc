#include "core/compat.h"
#include "app/app.h"
#include <stdio.h>
#include <string.h>
#include "core/common.h"
#include "core/client.h"
#include "gfx/render.h"
#include "game/layout.h"
#include "game/panel_draw.h"
#include "app/client_root.h"

#define LL client().layout.log_lines /* lines shown */

static void draw_log(void)
{
    int y;
    char buf[UI_LOG_WIDTH];
    // logtext
    if (client().chat.logtimer) {
        client().chat.logtimer--;
    } else {
        client().chat.logstart = 0;
    }

    for (y = 0; y < LL; y++) {
        app().renderer->puttext(PX(UI_LOG, 3), PY(UI_LOG, 4 + y * 10),
                                client().chat.logfont[LL - y - 1 + client().chat.logstart],
                                client().chat.logtext[LL - y - 1 + client().chat.logstart]);
    }

    client().chat.input[client().chat.in_len] = 0;
    if (client().chat.cur_pos - client().chat.view_pos > client().layout.log_cols - 4) {
        client().chat.view_pos = client().chat.cur_pos - (client().layout.log_cols - 4);
    }
    if (client().chat.cur_pos - 5 < client().chat.view_pos) {
        client().chat.view_pos = max(0, client().chat.cur_pos - 5);
    }
    /* the line from view_pos, at most the chat's width: input is 128 bytes, a modern
       chat line is wider (a copy of the whole width read past its end) */
    snprintf(buf, client().layout.log_cols, "%s", client().chat.input + client().chat.view_pos);

    if (client().layout.modern && !client().chat.chat_open) { /* the chat line is closed until Enter */
        app().renderer->puttext(PX(UI_LOG, 3), PY(UI_LOG, 9 + 10 * LL), 3, "Press Enter to chat");
    } else {
        app().renderer->puttext(PX(UI_LOG, 3), PY(UI_LOG, 9 + 10 * LL), 1, buf);
        app().renderer->put_char(PX(UI_LOG, 3 + 6 * (client().chat.cur_pos - client().chat.view_pos)),
                                 PY(UI_LOG, 9 + 10 * LL), 1, 127);
    }
}

const Panel log_panel = {UI_LOG, nullptr, draw_log, nullptr, false, false, nullptr, nullptr, true};
