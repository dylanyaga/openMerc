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
#include "game/log_scroll.h"
#include "app/client_root.h"

const std::vector<LogLine> &log_wrap(void)
{
    std::vector<LogLine> &lines = client().chat.wrapped;
    int fit = max(8, client().layout.log_cols) - 1; /* characters per line */

    if (client().chat.wrapped_width == fit) {
        return lines;
    }
    client().chat.wrapped_width = fit;
    lines.clear();
    for (int e = 0; e < XLL && client().chat.logtext[e][0]; e++) {
        const char *s = client().chat.logtext[e];
        std::vector<LogLine> pieces; /* in reading order */
        int off = 0, left = (int)strlen(s);

        while (true) {
            int n = fit;

            if (left <= fit) {
                pieces.push_back({e, off, left});
                break;
            }
            while (n > 0 && s[off + n] != ' ') { /* cut at the last space that fits */
                n--;
            }
            if (n == 0) { /* no space: cut the word */
                pieces.push_back({e, off, fit});
                off += fit;
                left -= fit;
            } else {
                pieces.push_back({e, off, n});
                off += n + 1;
                left -= n + 1;
            }
        }
        lines.insert(lines.end(), pieces.rbegin(), pieces.rend());
    }
    return lines;
}

int log_scroll_max(void)
{
    return max(0, (int)log_wrap().size() - client().layout.log_lines);
}

int log_scroll_mouse(int x, int y, int state)
{
    int top = log_scroll_max(), h = client().layout.panels[UI_LOGSCROLL].h;

    if (!client().layout.panels[UI_LOGSCROLL].w || !top || !ui_inside(UI_LOGSCROLL, x, y)) {
        return 0;
    }
    if (state == MS_LB_UP) {
        y -= client().layout.panels[UI_LOGSCROLL].y;
        if (y < 42) {
            client().chat.scroll(3);
        } else if (y >= h - 42) {
            client().chat.scroll(-3);
        } else { /* the track: jump there (top = the oldest) */
            client().chat.scroll(top - (y - 42) * top / max(1, h - 84 - 11) - client().chat.logstart);
        }
        app().sound->play("sfx/click.wav", -1000, 0);
    }
    return 1;
}
