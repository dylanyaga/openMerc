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
#include <string.h>
#include "core/common.h"
#include "core/client.h"
#include "gfx/render.h"
#include "game/layout.h"
#include "game/panel_draw.h"
#include "game/purse.h"
#include "app/client_root.h"

#define GOLD_COL rgb565(25, 40, 8) /* the frame's gold lines */

/* a pile of coins: the game's own picture of the gold and of the silver that lie on the ground (sprites 40 and 38:
   32 x 32 with a 16 x 8 pile in the middle), as it is, with the pile 10 in from x and centred up and down in the
   purse's 32 */
static void pile(int nr, int x, int y)
{
    app().renderer->copyspritex(nr, x + 2, y - 3, 0);
}

/* the table */
static void draw_table(void)
{
    int x = client().layout.panels[UI_PURSE].x, y = client().layout.panels[UI_PURSE].y,
        w = client().layout.panels[UI_PURSE].w;
    bool row = w > 2 * client().layout.panels[UI_PURSE].h; /* one row: gold, then silver */

    if (!w) {
        return;
    }
    pile(40, x, y);         /* the gold */
    pile(38, x + w / 2, y); /* the silver */
    app().renderer->xputtext(row ? x + 34 : x + 36, row ? y + 11 : y + 10, 1, "Gold %*d", row ? 7 : 9,
                             client().world.pl.gold / 100);
    app().renderer->xputtext(row ? x + w / 2 + 34 : x + 36, row ? y + 11 : y + 40, 1, "Silver %*d", row ? 3 : 7,
                             client().world.pl.gold % 100);
}

static int table_mouse(int x, int y, int state)
{
    return client().purse.mouse(x, y, state);
}

const Panel purse_panel = {UI_PURSE, table_mouse, draw_table};

/* ---- the window ---- */

static void button(int p, const char *label)
{
    const PursePart &part = Purse::parts[p];
    int x = client().layout.panels[UI_DIALOG].x + part.x, y = client().layout.panels[UI_DIALOG].y + part.y;

    app().renderer->fillrect(x, y, part.w, part.h, client().purse.hover == p ? rgb565(15, 0, 0) : 0);
    app().renderer->showbox(x, y, part.w, part.h, GOLD_COL);
    app().renderer->xputtext(x + (part.w - (int)strlen(label) * 6) / 2, y + 4, 1, (char *)"%s", label);
}

static void field(int p, int value)
{
    const PursePart &part = Purse::parts[p];
    int x = client().layout.panels[UI_DIALOG].x + part.x, y = client().layout.panels[UI_DIALOG].y + part.y;

    app().renderer->fillrect(x, y, part.w, part.h, 0);
    app().renderer->showbox(x, y, part.w, part.h, client().purse.focus == p ? COL_YELLOW : GOLD_COL);
    app().renderer->xputtext(x + part.w - 4 - 6 * 7, y + 3, 1, (char *)"%7d", value);
}

static void draw_dialog(void)
{
    int x = client().layout.panels[UI_DIALOG].x, y = client().layout.panels[UI_DIALOG].y;

    ui_draw_box(x, y, client().layout.panels[UI_DIALOG].w, client().layout.panels[UI_DIALOG].h);
    app().renderer->xputtext(x + 10, y + 8, 1, (char *)"Take money from your purse");
    app().renderer->xputtext(x + 10, y + 26, 1, (char *)"You have %dG %dS", client().world.pl.gold / 100,
                             client().world.pl.gold % 100);
    app().renderer->xputtext(x + 18, y + 53, 1, (char *)"Gold");
    field(Purse::F_GOLD, client().purse.gold);
    app().renderer->xputtext(x + 150, y + 53, 1, (char *)"Silver");
    field(Purse::F_SILVER, client().purse.silver);
    button(Purse::B_TAKE, "Take");
    button(Purse::B_CANCEL, "Cancel");
    if (client().world.pl.citem) {
        app().renderer->xputtext(x + 10, y + 106, 0, (char *)"Put down what you hold first.");
    } else {
        app().renderer->xputtext(x + 10, y + 106, 3, (char *)"Tab: next  Enter: take  Esc: cancel");
    }
}

static bool dialog_active(void)
{
    return client().purse.active();
}

static int dialog_mouse(int x, int y, int state)
{
    client().purse.dialog_mouse(x, y, state);
    return 1;
}

static void dialog_key(int vk)
{
    client().purse.key(vk);
}

static void dialog_character(int c)
{
    client().purse.character(c);
}

const Panel purse_dialog_panel = {UI_DIALOG, dialog_mouse, draw_dialog, dialog_active,
                                  true,      true,         dialog_key,  dialog_character};
