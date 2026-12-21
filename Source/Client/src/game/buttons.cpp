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
#include "gfx/render.h"
#include "game/layout.h"
#include "game/mouse.h"
#include "app/client_root.h"
#include "app/app.h"
#include "platform/sound.h"

/*
 * The buttons: in the Menu the window buttons, the speed and option buttons and the exit button; in the Hotkeys
 * the twelve user buttons (F1.. with Shift); and the four scroll arrows. Each of the Menu's is a row of Buttons:
 * where it is (inside UI_MENU), which part of the box is highlighted, what a right click explains and what a click
 * does. The hotkeys' places follow the window's columns (ui_hotkey_rect), the arrows are hit-tested with their
 * panels.
 */
struct Button {
    MenuButton at;           /* nr, and the Menu cell and label (col -1: not drawn in the Menu) */
    const char *help;        /* what a right click says, null = nothing */
    void (*command)(int nr); /* what a click does, null = nothing */
    void (*explain)(int nr); /* a right click's own code (instead of help) */
};

#define BTN_HOTKEY 16                /* the user buttons 16..27 (Shift-F1..F12) */
#define BTN_WINDOW UI_MENU_WINDOW_NR /* the Menu's window buttons, one per window but the Menu */

static void cmd_fast(int)
{
    client().commands.mode(2);
}

static void cmd_normal(int)
{
    client().commands.mode(1);
}

static void cmd_slow(int)
{
    client().commands.mode(0);
}

static void cmd_health(int)
{
    client().settings.pdata.show_proz = 1 - client().settings.pdata.show_proz;
}

static void cmd_hide(int)
{
    client().settings.pdata.hide = 1 - client().settings.pdata.hide;
}

static void cmd_names(int)
{
    client().settings.pdata.show_names = 1 - client().settings.pdata.show_names;
}

static void cmd_exit_game(int)
{
    client().input.xmove = 0;
    cmd_exit();
}

static void cmd_inv_up(int)
{
    if (client().screen.inv_pos > (unsigned)client().layout.inv_cols - 1) {
        client().screen.inv_pos -= client().layout.inv_cols;
    }
}

static void cmd_inv_down(int)
{
    if (client().screen.inv_pos < (unsigned)(UI_INV_SLOTS - client().layout.inv_cols * client().layout.inv_rows)) {
        client().screen.inv_pos += client().layout.inv_cols;
    }
}

static void cmd_skills_up(int)
{
    if (client().screen.skill_pos > 1) {
        client().screen.skill_pos -= 2;
    }
}

static void cmd_skills_down(int)
{
    if (client().screen.skill_pos < (unsigned)(client().layout.skill_count - client().layout.skill_rows)) {
        client().screen.skill_pos += 2;
    }
}

/* a user button: cast its skill or spell on the selected character */
static void cmd_user_button(int nr)
{
    int sk;

    if ((sk = client().settings.pdata.xbutton[nr - BTN_HOTKEY].skill_nr) != -1) {
        client().commands.skill(sk, client().input.selected_char, 1);
    } else {
        xlog(1, "This button is unassigned. Right click on a skill/spell, then right click on the button to assign "
                "it.");
    }
}

/* right click on a user button: assign the skill last right-clicked, or clear it */
static void help_user_button(int nr)
{
    if (client().input.last_skill != -1) {
        if (sorted_skill(client().input.last_skill).nr == client().settings.pdata.xbutton[nr - BTN_HOTKEY].skill_nr) {
            client().settings.pdata.xbutton[nr - BTN_HOTKEY].skill_nr = -1;
            strcpy(client().settings.pdata.xbutton[nr - BTN_HOTKEY].name, "-");
            xlog(1, "Shift-F%d, now unassigned.", nr - BTN_HOTKEY + 1);
        } else {
            client().settings.pdata.xbutton[nr - BTN_HOTKEY].skill_nr = sorted_skill(client().input.last_skill).nr;

            xlog(1, "Shift-F%d, now %s.", nr - BTN_HOTKEY + 1, sorted_skill(client().input.last_skill).name);
            /* the first 7 letters, zero-padded to the end (as strncpy did) */
            memset(client().settings.pdata.xbutton[nr - BTN_HOTKEY].name, 0,
                   sizeof(client().settings.pdata.xbutton[0].name));
            memcpy(client().settings.pdata.xbutton[nr - BTN_HOTKEY].name, sorted_skill(client().input.last_skill).name,
                   min(strlen(sorted_skill(client().input.last_skill).name),
                       sizeof(client().settings.pdata.xbutton[0].name) - 1));
        }
    } else {
        xlog(1, "Right click on a skill/spell first to assign it to a button.");
    }
}

/* a window button of the Menu: opens the window or closes it */
static void cmd_toggle_window(int nr)
{
    const int id = nr - BTN_WINDOW;

    ui_set_closed(id, !client().layout.windows[id].closed);
}

static void help_window_button(int nr)
{
    xlog(1, "Open or close the %s window.", ui_window_info[nr - BTN_WINDOW].title);
}

/* the Menu's buttons in the order they are looked for under the mouse, then the arrows (not in the Menu): the
   window buttons first (cells 0..6 of the first two rows), the speed and option buttons below them */
static const Button buttons[] = {
        {{BTN_WINDOW + 0, 0, 0, "Stats"}, nullptr, cmd_toggle_window, help_window_button},
        {{BTN_WINDOW + 1, 1, 0, "Map"}, nullptr, cmd_toggle_window, help_window_button},
        {{BTN_WINDOW + 2, 2, 0, "Spells"}, nullptr, cmd_toggle_window, help_window_button},
        {{BTN_WINDOW + 3, 3, 0, "Char"}, nullptr, cmd_toggle_window, help_window_button},
        {{BTN_WINDOW + 4, 0, 1, "Pack"}, nullptr, cmd_toggle_window, help_window_button},
        {{BTN_WINDOW + 5, 1, 1, "Hotkeys"}, nullptr, cmd_toggle_window, help_window_button},
        {{BTN_WINDOW + 6, 2, 1, "Chat"}, nullptr, cmd_toggle_window, help_window_button},
        {{0, 0, 2, "Fast"},
         "F1/FAST: Makes you move faster, but takes a lot more endurance. You will also be seen more easily.",
         cmd_fast,
         nullptr},
        {{1, 1, 2, "Normal"},
         "F2/NORMAL: Move at normal speed. Takes no endurance when not fighting.",
         cmd_normal,
         nullptr},
        {{2, 2, 2, "Slow"},
         "F3/SLOW: Makes you move slower. You regain endurance while not fighting. Decreases chances of being seen.",
         cmd_slow,
         nullptr},
        {{3, 3, 2, "Health"},
         "F4/HEALTH: Toggle whether the current health of all characters is displayed.",
         cmd_health,
         nullptr},
        {{5, 0, 3, "Hide"}, "F6/HIDE: Toggle whether walls and other high objects are displayed.", cmd_hide, nullptr},
        {{6, 1, 3, "Names"}, "F7/NAMES: Toggle whether the name of all characters is displayed.", cmd_names, nullptr},
        {{11, 3, 3, "Exit"},
         "F12/EXIT: Leave the game. Will cost you 50% health and 10% gold.",
         cmd_exit_game,
         nullptr},
        {{12, -1, -1, nullptr}, "Scroll inventory contents up.", cmd_inv_up, nullptr},
        {{13, -1, -1, nullptr}, "Scroll inventory contents down", cmd_inv_down, nullptr},
        {{14, -1, -1, nullptr}, "Scroll skill list up", cmd_skills_up, nullptr},
        {{15, -1, -1, nullptr}, "Scroll skill list down", cmd_skills_down, nullptr},
};

/* the hotkeys' buttons are not in the table: their places depend on the window's columns */
static const Button hotkey_button = {{BTN_HOTKEY, -1, -1, nullptr}, nullptr, cmd_user_button, help_user_button};

static const Button *find_button(int nr)
{
    if (nr >= BTN_HOTKEY && nr < BTN_HOTKEY + UI_HOTKEY_COUNT) {
        return &hotkey_button;
    }
    for (const Button &b : buttons) {
        if (b.at.nr == nr) {
            return &b;
        }
    }
    return nullptr;
}

/* the scroll arrows of the backpack and the skill list (12..15), -1 for none */
static int scroll_arrow(int x, int y)
{
    int px, py;

    // backpack scroll arrows
    px = x - client().layout.panels[UI_INV].x;
    py = y - client().layout.panels[UI_INV].y;
    if (client().layout.inv_cols * client().layout.inv_rows < UI_INV_SLOTS) {
        if (px > client().layout.inv_cols * 35 + 1 && py > 1 && px < client().layout.inv_cols * 35 + 11 && py < 34) {
            return 12;
        }
        if (px > client().layout.inv_cols * 35 + 1 && py > client().layout.inv_rows * 35 - 34 &&
            px < client().layout.inv_cols * 35 + 11 && py < client().layout.inv_rows * 35 - 1) {
            return 13;
        }
    }

    // skill scroll arrows
    px = x - client().layout.panels[UI_STATS].x;
    py = y - client().layout.panels[UI_STATS].y;
    if (client().layout.skill_rows < client().layout.skill_count) {
        py -= ui_row_top(8) - 2; /* from the bar's top */
        px -= client().layout.stat_wide + client().layout.stat_base;
        if (px > 206 && px < 218 && py >= 2 && py < ui_stats_bar_button() - 2) {
            return 14;
        }
        if (px > 206 && px < 218 && py >= ui_stats_bar_h() - ui_stats_bar_button() + 2 && py < ui_stats_bar_h() - 2) {
            return 15;
        }
    }
    return -1;
}

/* the Menu's button under the point, -1 for none */
static int menu_button_at(int x, int y)
{
    if (!client().layout.panels[UI_MENU].w) {
        return -1;
    }
    for (const Button &b : buttons) {
        if (b.at.col < 0) {
            continue;
        }
        const ui_rect r = ui_menu_cell(b.at.col, b.at.row);

        if (x >= r.x && y >= r.y && x < r.x + r.w && y < r.y + r.h) {
            client().input.hightlight = HL_BUTTONBOX;
            client().input.hightlight_sub = b.at.nr;
            client().input.cursor_type = CT_NONE;
            return b.at.nr;
        }
    }
    return -1;
}

int menu_button_count(void)
{
    int n = 0;

    for (const Button &b : buttons) {
        n += b.at.col >= 0;
    }
    return n;
}

const MenuButton &menu_button(int i)
{
    for (const Button &b : buttons) {
        if (b.at.col >= 0 && i-- == 0) {
            return b.at;
        }
    }
    return buttons[0].at;
}

void button_command(int nr)
{
    const Button *b = find_button(nr);

    if (b && b->command) {
        b->command(nr);
    }
}

void button_help(int nr)
{
    const Button *b = find_button(nr);

    if (!b) {
        return;
    }
    if (b->explain) {
        b->explain(nr);
    } else if (b->help) {
        xlog(1, "%s", b->help);
    }
}

static int click_button(int nr, int state)
{
    if (nr == -1) {
        return 0;
    }
    if (state == MS_LB_UP) {
        button_command(nr);
    }
    if (state == MS_RB_UP) {
        button_help(nr);
    }
    return 1;
}

int mouse_hotkeys(int x, int y, int state)
{
    int slot = ui_hotkey_at(x, y), nr = scroll_arrow(x, y);

    if (nr == -1 && slot >= 0) {
        client().input.hightlight = HL_BUTTONBOX;
        client().input.hightlight_sub = slot;
        client().input.cursor_type = CT_NONE;
        nr = BTN_HOTKEY + slot;
    }
    return click_button(nr, state);
}

int mouse_menu(int x, int y, int state)
{
    return click_button(menu_button_at(x, y), state);
}
