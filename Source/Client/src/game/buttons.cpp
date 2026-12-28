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
 * The buttons: in the Menu the window buttons, those for the speed and for hiding and the exit button; in the Hotkeys
 * the twelve user buttons (F1.. with Shift); and the four scroll arrows. Each of the Menu's is a row of Buttons:
 * where it is (inside UI_MENU), which part of the box is highlighted, what a right click explains and what a click
 * does. The hotkeys' places follow the window's columns (ui_hotkey_rect), the arrows are asked for
 * by the panels they scroll (mouse_inventory, mouse_stats).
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
    client().settings.pdata.show_proz = !client().settings.pdata.show_proz;
}

static void cmd_walls(int)
{
    client().settings.pdata.hide = !client().settings.pdata.hide;
}

static void cmd_trees(int)
{
    client().settings.hide_trees = !client().settings.hide_trees;
}

static void cmd_names(int)
{
    client().settings.pdata.show_names = !client().settings.pdata.show_names;
}

static void cmd_exit_game(int)
{
    client().input.xmove = 0;
    client().logout.request_exit();
}

void scroll_backpack(int rows)
{
    const Layout &l = client().layout;
    const int last = max(0, UI_INV_SLOTS - l.inv_cols * l.inv_rows);

    client().screen.inv_pos = (unsigned)max(0, min(last, (int)client().screen.inv_pos + rows * l.inv_cols));
}

void scroll_skills(int rows)
{
    const int last = max(0, client().layout.skill_count - client().layout.skill_rows);

    client().screen.skill_pos = (unsigned)max(0, min(last, (int)client().screen.skill_pos + rows));
}

static void cmd_inv_up(int)
{
    scroll_backpack(-1);
}

static void cmd_inv_down(int)
{
    scroll_backpack(1);
}

static void cmd_skills_up(int)
{
    scroll_skills(-2);
}

static void cmd_skills_down(int)
{
    scroll_skills(2);
}

/* a user button: cast its skill or spell on the selected character */
static void cmd_user_button(int nr)
{
    int sk;

    if ((sk = client().settings.pdata.xbutton[nr - BTN_HOTKEY].skill_nr) != -1) {
        client().commands.skill(sk, client().input.selected_char);
    } else {
        xlog(1, "This button is unassigned. Right click on a skill/spell, then right click on the button to assign "
                "it.");
    }
}

/* right click on a user button: assign the skill last right-clicked, or clear it */
static void help_user_button(int nr)
{
    const int n = nr - BTN_HOTKEY, skill = client().input.last_skill;
    xbutton button = client().settings.pdata.xbutton[n]; /* (a copy: the record is packed) */

    if (skill == -1) {
        xlog(1, "Right click on a skill/spell first to assign it to a button.");
        return;
    }
    memset(button.name, 0, sizeof(button.name)); /* the .moa file stores the whole field */
    if (button.skill_nr == skill) {
        button.skill_nr = -1;
        button.name[0] = '-';
        xlog(1, "Shift-F%d, now unassigned.", n + 1);
    } else {
        button.skill_nr = skill;
        snprintf(button.name, sizeof(button.name), "%.7s", skill_table[skill].name);
        xlog(1, "Shift-F%d, now %s.", n + 1, skill_table[skill].name);
    }
    client().settings.pdata.xbutton[n] = button;
}

/* what is lit in the Menu: the speed in use, the open windows, and what is hidden */
static bool speed_in_use(int nr)
{
    return client().world.pl.mode == 2 - nr;
}

static bool window_open(int nr)
{
    return !client().layout.windows[nr - BTN_WINDOW].closed;
}

static bool walls_hidden(int)
{
    return client().settings.pdata.hide != 0;
}

static bool trees_hidden(int)
{
    return client().settings.hide_trees != 0;
}

static bool names_hidden(int)
{
    return client().settings.pdata.show_names == 0;
}

static bool health_hidden(int)
{
    return client().settings.pdata.show_proz == 0;
}

/* a window button of the Menu: opens the window or closes it */
static void cmd_toggle_window(int nr)
{
    const int id = nr - BTN_WINDOW;

    ui_set_closed(id, !client().layout.windows[id].closed);
}

static void help_window_button(int nr)
{
    xlog(1, "Open or close the %s window.", ui_window_title(nr - BTN_WINDOW));
}

/* the Menu's buttons in the order they are looked for under the mouse, then the arrows (not in the Menu). By row: the
   windows (two), the speed, what is hidden, Exit; menu_headings says what stands before them */
static const Button buttons[] = {
        {{BTN_WINDOW + 0, 0, 0, "Stats", window_open}, nullptr, cmd_toggle_window, help_window_button},
        {{BTN_WINDOW + 1, 1, 0, "Map", window_open}, nullptr, cmd_toggle_window, help_window_button},
        {{BTN_WINDOW + 2, 2, 0, "Spells", window_open}, nullptr, cmd_toggle_window, help_window_button},
        {{BTN_WINDOW + 3, 3, 0, "Char", window_open}, nullptr, cmd_toggle_window, help_window_button},
        {{BTN_WINDOW + 4, 0, 1, "Pack", window_open}, nullptr, cmd_toggle_window, help_window_button},
        {{BTN_WINDOW + 5, 1, 1, "Hotkeys", window_open}, nullptr, cmd_toggle_window, help_window_button},
        {{BTN_WINDOW + 6, 2, 1, "Chat", window_open}, nullptr, cmd_toggle_window, help_window_button},
        {{BTN_WINDOW + 7, 3, 1, "Quests", window_open}, nullptr, cmd_toggle_window, help_window_button},
        {{0, 0, 2, "Fast", speed_in_use},
         "F1/FAST: Makes you move faster, but takes a lot more endurance. You will also be seen more easily.",
         cmd_fast,
         nullptr},
        {{1, 1, 2, "Normal", speed_in_use},
         "F2/NORMAL: Move at normal speed. Takes no endurance when not fighting.",
         cmd_normal,
         nullptr},
        {{2, 2, 2, "Slow", speed_in_use},
         "F3/SLOW: Makes you move slower. You regain endurance while not fighting. Decreases chances of being seen.",
         cmd_slow,
         nullptr},
        {{5, 0, 3, "Walls", walls_hidden},
         "F6/WALLS: Hide or show the walls and pillars in front of you.",
         cmd_walls,
         nullptr},
        {{7, 1, 3, "Trees", trees_hidden}, "F8/TREES: Hide or show the trees in front of you.", cmd_trees, nullptr},
        {{6, 2, 3, "Names", names_hidden}, "F7/NAMES: Hide or show the names of all characters.", cmd_names, nullptr},
        {{3, 3, 3, "Health", health_hidden},
         "F4/HEALTH: Hide or show the health of all characters.",
         cmd_health,
         nullptr},
        {{11, 3, 4, "Exit", nullptr, true},
         "F12/EXIT: Leave the game. Will cost you 50% health and 10% gold.",
         cmd_exit_game,
         nullptr},
        {{12, -1, -1, nullptr, nullptr}, "Scroll inventory contents up.", cmd_inv_up, nullptr},
        {{13, -1, -1, nullptr, nullptr}, "Scroll inventory contents down", cmd_inv_down, nullptr},
        {{14, -1, -1, nullptr, nullptr}, "Scroll skill list up", cmd_skills_up, nullptr},
        {{15, -1, -1, nullptr, nullptr}, "Scroll skill list down", cmd_skills_down, nullptr},
};

/* the hotkeys' buttons are not in the table: their places depend on the window's columns */
static const Button hotkey_button = {
        {BTN_HOTKEY, -1, -1, nullptr, nullptr}, nullptr, cmd_user_button, help_user_button};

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

/* drawn in the Menu and there to be clicked: once the server has ended the game only what can still be done */
static bool in_menu(const Button &b)
{
    return b.at.col >= 0 && (b.at.stays || !client().logout.do_exit);
}

/* the backpack's scroll arrow at the point (12 up, 13 down), -1 for none */
static int backpack_arrow(int x, int y)
{
    const ui_rect bar = ui_backpack_bar();

    if (!bar.has(x, y)) {
        return -1;
    }
    return y < bar.y + UI_BACKPACK_BUTTON ? 12 : y >= bar.y + bar.h - UI_BACKPACK_BUTTON ? 13 : -1;
}

/* the skill list's scroll arrow at the point (14 up, 15 down), -1 for none */
static int skill_arrow(int x, int y)
{
    const Layout &l = client().layout;
    const int px = x - l.panels[UI_STATS].x - l.stat_wide - l.stat_base;
    const int py = y - l.panels[UI_STATS].y - (ui_row_top(8) - 2); /* from the bar's top */

    if (l.skill_rows >= l.skill_count || px <= 206 || px >= 218) {
        return -1;
    }
    if (py >= 2 && py < ui_stats_bar_button() - 2) {
        return 14;
    }
    return py >= ui_stats_bar_h() - ui_stats_bar_button() + 2 && py < ui_stats_bar_h() - 2 ? 15 : -1;
}

/* the Menu's button under the point, -1 for none */
static int menu_button_at(int x, int y)
{
    if (!client().layout.panels[UI_MENU].w) {
        return -1;
    }
    for (const Button &b : buttons) {
        if (in_menu(b) && ui_menu_cell(b.at.col, b.at.row).has(x, y)) {
            client().input.hightlight = HL_BUTTONBOX;
            client().input.hightlight_sub = b.at.nr;
            client().input.cursor_type = CT_NONE;
            return b.at.nr;
        }
    }
    return -1;
}

std::span<const MenuHeading> menu_headings(void)
{
    static constexpr MenuHeading all[] = {{0, "Game Menus"}, {2, "Character Speed"}, {3, "Hide"}};

    return client().logout.do_exit ? std::span<const MenuHeading>() : all;
}

int menu_button_count(void)
{
    int n = 0;

    for (const Button &b : buttons) {
        n += in_menu(b);
    }
    return n;
}

const MenuButton &menu_button(int i)
{
    for (const Button &b : buttons) {
        if (in_menu(b) && i-- == 0) {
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
    int slot = ui_hotkey_at(x, y);

    if (slot < 0) {
        return 0;
    }
    client().input.hightlight = HL_BUTTONBOX;
    client().input.hightlight_sub = slot;
    client().input.cursor_type = CT_NONE;
    return click_button(BTN_HOTKEY + slot, state);
}

int mouse_backpack_arrows(int x, int y, int state)
{
    return click_button(backpack_arrow(x, y), state);
}

int mouse_skill_arrows(int x, int y, int state)
{
    return click_button(skill_arrow(x, y), state);
}

int mouse_menu(int x, int y, int state)
{
    return click_button(menu_button_at(x, y), state);
}
