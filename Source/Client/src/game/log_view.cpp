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
#include "game/log_scroll.h"
#include "app/client_root.h"

#define LL client().layout.log_lines /* lines shown */

static void draw_log(void)
{
    int y;
    char buf[UI_LOG_WIDTH];
    // logtext
    if (client().screen.subframe) { /* an extra draw between ticks: the timer counts ticks */
    } else if (client().chat.logtimer) {
        client().chat.logtimer--;
    } else {
        client().chat.logstart = 0;
    }

    const std::vector<LogLine> lines = log_wrap();
    client().chat.logstart = min(client().chat.logstart, max(0, (int)lines.size() - LL)); /* a wider chat holds fewer */
    for (y = 0; y < LL; y++) {
        size_t i = (size_t)(LL - y - 1 + client().chat.logstart);
        if (i >= lines.size()) {
            continue;
        }
        char piece[UI_LOG_WIDTH];
        snprintf(piece, sizeof piece, "%.*s", lines[i].len, client().chat.logtext[lines[i].entry] + lines[i].off);
        app().renderer->puttext(PX(UI_LOG, 3), PY(UI_LOG, 4 + y * 10), client().chat.logfont[lines[i].entry], piece);
    }

    client().chat.input[client().chat.in_len] = 0;
    if (client().chat.cur_pos - client().chat.view_pos > client().layout.log_cols - 4) {
        client().chat.view_pos = client().chat.cur_pos - (client().layout.log_cols - 4);
    }
    if (client().chat.cur_pos - 5 < client().chat.view_pos) {
        client().chat.view_pos = max(0, client().chat.cur_pos - 5);
    }
    /* the line from view_pos, at most the chat's width: input is 128 bytes, the
       chat line is wider (a copy of the whole width read past its end) */
    snprintf(buf, client().layout.log_cols, "%s", client().chat.input + client().chat.view_pos);

    if (!client().chat.chat_open) { /* the chat line is closed until Enter */
        app().renderer->puttext(PX(UI_LOG, 3), PY(UI_LOG, 9 + 10 * LL), 3, "Press Enter to chat");
    } else {
        app().renderer->puttext(PX(UI_LOG, 3), PY(UI_LOG, 9 + 10 * LL), 1, buf);
        app().renderer->put_char(PX(UI_LOG, 3 + 6 * (client().chat.cur_pos - client().chat.view_pos)),
                                 PY(UI_LOG, 9 + 10 * LL), 1, 127);
    }
}

const Panel log_panel = {UI_LOG, nullptr, draw_log, nullptr, false, false, nullptr, nullptr, true};
