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

int trans_button(int x, int y)
{
    int n;
    int tx, ty, px, py;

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

    tx = x - client().layout.panels[UI_BUTTONS].x;
    ty = y - client().layout.panels[UI_BUTTONS].y - 52;
    for (n = 0; n < 4; n++) {
        if (tx >= 0 && tx <= 41 && ty >= 0 && ty <= 14) {
            client().input.hightlight = HL_BUTTONBOX;
            client().input.hightlight_sub = n;
            client().input.cursor_type = CT_NONE;
            return n;
        }
        tx -= 49;
    }

    tx = x - client().layout.panels[UI_BUTTONS].x;
    ty = y - client().layout.panels[UI_BUTTONS].y - 68;
    for (n = 0; n < 4; n++) {
        if (tx >= 0 && tx <= 41 && ty >= 0 && ty <= 14) {
            client().input.hightlight = HL_BUTTONBOX;
            client().input.hightlight_sub = n + 4;
            client().input.cursor_type = CT_NONE;
            return n + 4;
        }
        tx -= 49;
    }

    tx = x - client().layout.panels[UI_BUTTONS].x;
    ty = y - client().layout.panels[UI_BUTTONS].y - 84;
    for (n = 0; n < 4; n++) {
        if (tx >= 0 && tx <= 41 && ty >= 0 && ty <= 14) {
            client().input.hightlight = HL_BUTTONBOX;
            client().input.hightlight_sub = n + 8;
            client().input.cursor_type = CT_NONE;
            return n + 8;
        }
        tx -= 49;
    }

    tx = x - client().layout.panels[UI_BUTTONS].x;
    ty = y - client().layout.panels[UI_BUTTONS].y - 4;
    for (n = 0; n < 4; n++) {
        if (tx >= 0 && tx <= 41 && ty >= 0 && ty <= 14) {
            client().input.hightlight = HL_BUTTONBOX;
            client().input.hightlight_sub = n;
            client().input.cursor_type = CT_NONE;
            return n + 16;
        }
        tx -= 49;
    }

    tx = x - client().layout.panels[UI_BUTTONS].x;
    ty = y - client().layout.panels[UI_BUTTONS].y - 19;
    for (n = 0; n < 4; n++) {
        if (tx >= 0 && tx <= 41 && ty >= 0 && ty <= 14) {
            client().input.hightlight = HL_BUTTONBOX;
            client().input.hightlight_sub = n + 4;
            client().input.cursor_type = CT_NONE;
            return n + 20;
        }
        tx -= 49;
    }

    tx = x - client().layout.panels[UI_BUTTONS].x;
    ty = y - client().layout.panels[UI_BUTTONS].y - 34;
    for (n = 0; n < 4; n++) {
        if (tx >= 0 && tx <= 41 && ty >= 0 && ty <= 14) {
            client().input.hightlight = HL_BUTTONBOX;
            client().input.hightlight_sub = n + 8;
            client().input.cursor_type = CT_NONE;
            return n + 24;
        }
        tx -= 49;
    }

    return -1;
}

void button_command(int nr)
{
    int sk;

    switch (nr) {
    case 0:
        client().commands.mode(2);
        break;
    case 1:
        client().commands.mode(1);
        break;
    case 2:
        client().commands.mode(0);
        break;
    case 3:
        client().settings.pdata.show_proz = 1 - client().settings.pdata.show_proz;
        break;
    case 4:
        client().settings.do_alpha = 1 - client().settings.do_alpha;
        app().renderer->invalidate_alpha();
        break;
    case 5:
        client().settings.pdata.hide = 1 - client().settings.pdata.hide;
        break;
    case 6:
        client().settings.pdata.show_names = 1 - client().settings.pdata.show_names;
        break;
    case 7:
        break;
    case 11:
        client().input.xmove = 0;
        cmd_exit();
        break; // exit

    case 12:
        if (client().screen.inv_pos > (unsigned)client().layout.inv_cols - 1) {
            client().screen.inv_pos -= client().layout.inv_cols;
        }
        break;
    case 13:
        if (client().screen.inv_pos < (unsigned)(UI_INV_SLOTS - client().layout.inv_cols * client().layout.inv_rows)) {
            client().screen.inv_pos += client().layout.inv_cols;
        }
        break;

    case 14:
        if (client().screen.skill_pos > 1) {
            client().screen.skill_pos -= 2;
        }
        break;
    case 15:
        if (client().screen.skill_pos < (unsigned)(client().layout.skill_count - client().layout.skill_rows)) {
            client().screen.skill_pos += 2;
        }
        break;

    case 16:
    case 17:
    case 18:
    case 19:
    case 20:
    case 21:
    case 22:
    case 23:
    case 24:
    case 25:
    case 26:
    case 27:
        if ((sk = client().settings.pdata.xbutton[nr - 16].skill_nr) != -1) {
            client().commands.skill(sk, client().input.selected_char, 1); //pdata.xbutton[nr-16].skill_strength);
        } else {
            xlog(1, "This button is unassigned. Right click on a skill/spell, then right click on the button to assign "
                    "it.");
        }
        break;

    default:
        break;
    }
}

void button_help(int nr)
{
    switch (nr) {
    case 0:
        xlog(1, "F1/FAST: Makes you move faster, but takes a lot more endurance. You will also be seen more easily.");
        break;
    case 1:
        xlog(1, "F2/NORMAL: Move at normal speed. Takes no endurance when not fighting.");
        break;
    case 2:
        xlog(1, "F3/SLOW: Makes you move slower. You regain endurance while not fighting. Decreases chances of being "
                "seen.");
        break;
    case 3:
        xlog(1, "F4/HEALTH: Toggle whether the current health of all characters is displayed.");
        break;
    case 4:
        break;
    case 5:
        xlog(1, "F6/HIDE: Toggle whether walls and other high objects are displayed.");
        break;
    case 6:
        xlog(1, "F7/NAMES: Toggle whether the name of all characters is displayed.");
        break;
    case 7:
        break;
    case 11:
        xlog(1, "F12/EXIT: Leave the game. Will cost you 50%% health and 10%% gold.");
        break; // exit

    case 12:
        xlog(1, "Scroll inventory contents up.");
        break;
    case 13:
        xlog(1, "Scroll inventory contents down");
        break;

    case 14:
        xlog(1, "Scroll skill list up");
        break;
    case 15:
        xlog(1, "Scroll skill list down");
        break;

    case 16:
    case 17:
    case 18:
    case 19:
    case 20:
    case 21:
    case 22:
    case 23:
    case 24:
    case 25:
    case 26:
    case 27:
        if (client().input.last_skill != -1) {
            if (sorted_skill(client().input.last_skill).nr == client().settings.pdata.xbutton[nr - 16].skill_nr) {
                client().settings.pdata.xbutton[nr - 16].skill_nr = -1;
                strcpy(client().settings.pdata.xbutton[nr - 16].name, "-");
                xlog(1, "Shift-F%d, now unassigned.", nr - 15);
            } else {
                client().settings.pdata.xbutton[nr - 16].skill_nr = sorted_skill(client().input.last_skill).nr;
                //                    pdata.xbutton[nr-16].skill_strength=1;

                xlog(1, "Shift-F%d, now %s.", nr - 15, sorted_skill(client().input.last_skill).name);
                /* the first 7 letters, zero-padded to the end (as strncpy did) */
                memset(client().settings.pdata.xbutton[nr - 16].name, 0,
                       sizeof(client().settings.pdata.xbutton[0].name));
                memcpy(client().settings.pdata.xbutton[nr - 16].name, sorted_skill(client().input.last_skill).name,
                       min(strlen(sorted_skill(client().input.last_skill).name),
                           sizeof(client().settings.pdata.xbutton[0].name) - 1));
            }
        } else {
            xlog(1, "Right click on a skill/spell first to assign it to a button.");
        }
        break;

    default:
        break;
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
