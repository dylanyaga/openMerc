#include "core/compat.h"
#include "app/app.h"
#include <string.h>
#include "core/common.h"
#include "core/client.h"
#include "gfx/render.h"
#include "Common/packet.h"
#include "game/layout.h"
#include "game/purse.h"
#include "app/client_root.h"

void cmd3(int cmd, int x, int y, int z);

extern int RED, GREEN, BLUE;

#define GOLD_COL ((unsigned short)((25 << 11) | (40 << 5) | 8)) /* the frame's gold lines */

static int win_open, focus, gold, silver; /* the window, its fields */
static int hover = -1;                    /* the button under the mouse */

/* the window's parts, relative to UI_DIALOG */
#define F_GOLD   0
#define F_SILVER 1
#define B_TAKE   2
#define B_CANCEL 3
static const struct ui_rect part[4] = {
        {60, 50, 72, 14},  /* F_GOLD */
        {200, 50, 40, 14}, /* F_SILVER */
        {50, 80, 80, 18},  /* B_TAKE */
        {150, 80, 80, 18}, /* B_CANCEL */
};

static int in_part(int p, int x, int y)
{
    x -= client().layout.panels[UI_DIALOG].x + part[p].x;
    y -= client().layout.panels[UI_DIALOG].y + part[p].y;
    return x >= 0 && y >= 0 && x < part[p].w && y < part[p].h;
}

/* ---- the table ---- */

void purse_draw(void)
{
    int x = client().layout.panels[UI_PURSE].x, y = client().layout.panels[UI_PURSE].y;

    if (!client().layout.panels[UI_PURSE].w) {
        return;
    }
    if (client().layout.panels[UI_PURSE].w > 2 * client().layout.panels[UI_PURSE].h) { /* one row: gold, then silver */
        app().renderer->xputtext(x + 34, y + 11, 1, "Gold %7d", client().world.pl.gold / 100);
        app().renderer->xputtext(x + client().layout.panels[UI_PURSE].w / 2 + 34, y + 11, 1, "Silver %3d",
                                 client().world.pl.gold % 100);
        return;
    }
    app().renderer->xputtext(x + 36, y + 10, 1, "Gold   %7d", client().world.pl.gold / 100);
    app().renderer->xputtext(x + 36, y + 40, 1, "Silver %7d", client().world.pl.gold % 100);
}

int purse_mouse(int x, int y, int state)
{
    if (!client().layout.panels[UI_PURSE].w || !ui_inside(UI_PURSE, x, y)) {
        return 0;
    }
    client().input.cursor_type = CT_TAKE;
    if (state == MS_LB_UP) {
        win_open = 1;
        gold = silver = 0;
        /* the pile clicked: gold first (left, or the top row) */
        if (client().layout.panels[UI_PURSE].w > 2 * client().layout.panels[UI_PURSE].h) {
            focus = (x - client().layout.panels[UI_PURSE].x) < client().layout.panels[UI_PURSE].w / 2 ? F_GOLD
                                                                                                      : F_SILVER;
        } else {
            focus = (y - client().layout.panels[UI_PURSE].y) < 30 ? F_GOLD : F_SILVER;
        }
    }
    return 1;
}

/* ---- the window ---- */

int purse_active(void)
{
    return win_open;
}

/* never more than the character has */
static void clamp(void)
{
    if (gold > client().world.pl.gold / 100) {
        gold = client().world.pl.gold / 100;
    }
    if (silver > 99) {
        silver = 99;
    }
    if (gold * 100 + silver > client().world.pl.gold) {
        silver = client().world.pl.gold - gold * 100;
    }
}

static void take(void)
{
    int amount = gold * 100 + silver;

    if (amount > 0 && amount <= client().world.pl.gold && !client().world.pl.citem) {
        cmd3(CL_CMD_INV, 2, amount, client().input.selected_char); /* the money goes onto the cursor */
        win_open = 0;
    }
}

static void button(int p, const char *label)
{
    int x = client().layout.panels[UI_DIALOG].x + part[p].x, y = client().layout.panels[UI_DIALOG].y + part[p].y;

    app().renderer->fillrect(x, y, part[p].w, part[p].h, hover == p ? (unsigned short)(RED & 0x7800) : 0);
    app().renderer->showbox(x, y, part[p].w, part[p].h, GOLD_COL);
    app().renderer->xputtext(x + (part[p].w - (int)strlen(label) * 6) / 2, y + 4, 1, (char *)"%s", label);
}

static void field(int p, int value)
{
    int x = client().layout.panels[UI_DIALOG].x + part[p].x, y = client().layout.panels[UI_DIALOG].y + part[p].y;

    app().renderer->fillrect(x, y, part[p].w, part[p].h, 0);
    app().renderer->showbox(x, y, part[p].w, part[p].h, focus == p ? (unsigned short)0xFFE0 : GOLD_COL);
    app().renderer->xputtext(x + part[p].w - 4 - 6 * 7, y + 3, 1, (char *)"%7d", value);
}

void purse_draw_dialog(void)
{
    int x = client().layout.panels[UI_DIALOG].x, y = client().layout.panels[UI_DIALOG].y;

    if (!win_open) {
        return;
    }
    ui_draw_box(x, y, client().layout.panels[UI_DIALOG].w, client().layout.panels[UI_DIALOG].h);
    app().renderer->xputtext(x + 10, y + 8, 1, (char *)"Take money from your purse");
    app().renderer->xputtext(x + 10, y + 26, 1, (char *)"You have %dG %dS", client().world.pl.gold / 100,
                             client().world.pl.gold % 100);
    app().renderer->xputtext(x + 18, y + 53, 1, (char *)"Gold");
    field(F_GOLD, gold);
    app().renderer->xputtext(x + 150, y + 53, 1, (char *)"Silver");
    field(F_SILVER, silver);
    button(B_TAKE, "Take");
    button(B_CANCEL, "Cancel");
    if (client().world.pl.citem) {
        app().renderer->xputtext(x + 10, y + 106, 0, (char *)"Put down what you hold first.");
    } else {
        app().renderer->xputtext(x + 10, y + 106, 3, (char *)"Tab: next  Enter: take  Esc: cancel");
    }
}

void purse_dialog_mouse(int x, int y, int state)
{
    int p;

    hover = -1;
    for (p = 0; p < 4; p++) {
        if (in_part(p, x, y)) {
            if (p >= B_TAKE) {
                hover = p;
            }
            if (state == MS_LB_UP) {
                if (p == B_TAKE) {
                    take();
                } else if (p == B_CANCEL) {
                    win_open = 0;
                } else {
                    focus = p;
                }
            }
        }
    }
}

void purse_char(int c)
{
    int *v = focus == F_GOLD ? &gold : &silver;

    if (c == 13) {
        take();
    } else if (c >= '0' && c <= '9' && *v < 10000000) {
        *v = *v * 10 + (c - '0');
        clamp();
    }
}

void purse_key(int vk)
{
    int *v = focus == F_GOLD ? &gold : &silver;

    if (vk == 27) { /* Esc */
        win_open = 0;
    } else if (vk == 9) { /* Tab */
        focus = 1 - focus;
    } else if (vk == 8) { /* Backspace */
        *v /= 10;
    }
}
