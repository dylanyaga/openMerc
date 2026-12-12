#include "core/compat.h"
#include "app/app.h"
#include "platform/sound.h"
#include "core/common.h"
#include "core/client.h"
#include "game/layout.h"
#include "game/log_scroll.h"
#include "app/client_root.h"

int log_scroll_max(void)
{
    int n;

    for (n = 0; n < XLL && client().chat.logtext[n][0]; n++) {
    }
    return max(0, n - client().layout.log_lines);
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
            client().chat.logstart = min(top, client().chat.logstart + 3);
        } else if (y >= h - 42) {
            client().chat.logstart = max(0, client().chat.logstart - 3);
        } else { /* the track: jump there (top = the oldest) */
            client().chat.logstart = top - min(top, max(0, (y - 42) * top / max(1, h - 84 - 11)));
        }
        client().chat.logtimer = TICKS * 30;
        app().sound->play("sfx/click.wav", -1000, 0);
    }
    return 1;
}
