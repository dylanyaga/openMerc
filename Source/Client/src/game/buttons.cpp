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
 * The buttons: the speed and option buttons, the exit button, the twelve
 * user buttons (F5.. with Shift) and the four scroll arrows. Each is a row of
 * Buttons: where it is (inside UI_BUTTONS; the arrows are hit-tested with
 * their panels), which part of the box is highlighted, what a right click
 * explains and what a click does.
 */
struct Button {
    int nr;
    int x, y;                /* top left inside UI_BUTTONS, x = -1: hit-tested by trans_button */
    int sub;                 /* the highlighted part (HL_BUTTONBOX), -1 none */
    const char *help;        /* what a right click says, null = nothing */
    void (*command)(int nr); /* what a click does, null = nothing */
    void (*explain)(int nr); /* a right click's own code (instead of help) */
};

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

static void cmd_alpha(int)
{
    client().settings.do_alpha = 1 - client().settings.do_alpha;
    app().renderer->invalidate_alpha();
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

    if ((sk = client().settings.pdata.xbutton[nr - 16].skill_nr) != -1) {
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
        if (sorted_skill(client().input.last_skill).nr == client().settings.pdata.xbutton[nr - 16].skill_nr) {
            client().settings.pdata.xbutton[nr - 16].skill_nr = -1;
            strcpy(client().settings.pdata.xbutton[nr - 16].name, "-");
            xlog(1, "Shift-F%d, now unassigned.", nr - 15);
        } else {
            client().settings.pdata.xbutton[nr - 16].skill_nr = sorted_skill(client().input.last_skill).nr;

            xlog(1, "Shift-F%d, now %s.", nr - 15, sorted_skill(client().input.last_skill).name);
            /* the first 7 letters, zero-padded to the end (as strncpy did) */
            memset(client().settings.pdata.xbutton[nr - 16].name, 0, sizeof(client().settings.pdata.xbutton[0].name));
            memcpy(client().settings.pdata.xbutton[nr - 16].name, sorted_skill(client().input.last_skill).name,
                   min(strlen(sorted_skill(client().input.last_skill).name),
                       sizeof(client().settings.pdata.xbutton[0].name) - 1));
        }
    } else {
        xlog(1, "Right click on a skill/spell first to assign it to a button.");
    }
}

/* in the order they are looked for under the mouse (the arrows are not looked for here) */
static const Button buttons[] = {
        {0, 0, 52, 0,
         "F1/FAST: Makes you move faster, but takes a lot more endurance. You will also be seen more easily.", cmd_fast,
         nullptr},
        {1, 49, 52, 1, "F2/NORMAL: Move at normal speed. Takes no endurance when not fighting.", cmd_normal, nullptr},
        {2, 98, 52, 2,
         "F3/SLOW: Makes you move slower. You regain endurance while not fighting. Decreases chances of being seen.",
         cmd_slow, nullptr},
        {3, 147, 52, 3, "F4/HEALTH: Toggle whether the current health of all characters is displayed.", cmd_health,
         nullptr},
        {4, 0, 68, 4, nullptr, cmd_alpha, nullptr},
        {5, 49, 68, 5, "F6/HIDE: Toggle whether walls and other high objects are displayed.", cmd_hide, nullptr},
        {6, 98, 68, 6, "F7/NAMES: Toggle whether the name of all characters is displayed.", cmd_names, nullptr},
        {7, 147, 68, 7, nullptr, nullptr, nullptr},
        {8, 0, 84, 8, nullptr, nullptr, nullptr},
        {9, 49, 84, 9, nullptr, nullptr, nullptr},
        {10, 98, 84, 10, nullptr, nullptr, nullptr},
        {11, 147, 84, 11, "F12/EXIT: Leave the game. Will cost you 50% health and 10% gold.", cmd_exit_game, nullptr},
        {16, 0, 4, 0, nullptr, cmd_user_button, help_user_button},
        {17, 49, 4, 1, nullptr, cmd_user_button, help_user_button},
        {18, 98, 4, 2, nullptr, cmd_user_button, help_user_button},
        {19, 147, 4, 3, nullptr, cmd_user_button, help_user_button},
        {20, 0, 19, 4, nullptr, cmd_user_button, help_user_button},
        {21, 49, 19, 5, nullptr, cmd_user_button, help_user_button},
        {22, 98, 19, 6, nullptr, cmd_user_button, help_user_button},
        {23, 147, 19, 7, nullptr, cmd_user_button, help_user_button},
        {24, 0, 34, 8, nullptr, cmd_user_button, help_user_button},
        {25, 49, 34, 9, nullptr, cmd_user_button, help_user_button},
        {26, 98, 34, 10, nullptr, cmd_user_button, help_user_button},
        {27, 147, 34, 11, nullptr, cmd_user_button, help_user_button},
        {12, -1, -1, -1, "Scroll inventory contents up.", cmd_inv_up, nullptr},
        {13, -1, -1, -1, "Scroll inventory contents down", cmd_inv_down, nullptr},
        {14, -1, -1, -1, "Scroll skill list up", cmd_skills_up, nullptr},
        {15, -1, -1, -1, "Scroll skill list down", cmd_skills_down, nullptr},
};

static const Button *find_button(int nr)
{
    for (const Button &b : buttons) {
        if (b.nr == nr) {
            return &b;
        }
    }
    return nullptr;
}

int trans_button(int x, int y)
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
        py -= ui_row_top(8) - 114; /* where the skill rows start */
        px -= client().layout.stat_wide;
        if (px > 206 && py > 113 && px < 218 && py < 148) {
            return 14;
        }
        if (px > 206 && py > 78 + client().layout.skill_rows * 14 && px < 218 &&
            py < 112 + client().layout.skill_rows * 14) {
            return 15;
        }
    }

    px = x - client().layout.panels[UI_BUTTONS].x;
    py = y - client().layout.panels[UI_BUTTONS].y;
    for (const Button &b : buttons) {
        int tx = px - b.x, ty = py - b.y;

        if (b.x >= 0 && tx >= 0 && tx <= 41 && ty >= 0 && ty <= 14) {
            client().input.hightlight = HL_BUTTONBOX;
            client().input.hightlight_sub = b.sub;
            client().input.cursor_type = CT_NONE;
            return b.nr;
        }
    }

    return -1;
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

int mouse_buttonbox(int x, int y, int state)
{
    int nr;

    nr = trans_button(x, y);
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
