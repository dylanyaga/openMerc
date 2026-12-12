#include "core/compat.h"
#pragma hdrstop
#include "platform/platform.h"
#include "platform/keys.h"
#include "core/common.h"
#include "Common/packet.h"
#include "core/client.h"
#include "gfx/render.h"
#include "game/layout.h"
#include "game/purse.h"
#include "game/panel.h"
#include "game/panels.h"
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

void reset_block(void)
{
    int n;

    if (client().world.pl.citem) {
        if (client().world.pl.citem_p & PL_HEAD) {
            client().screen.inv_block[WN_HEAD] = 0;
        } else {
            client().screen.inv_block[WN_HEAD] = 1;
        }
        if (client().world.pl.citem_p & PL_NECK) {
            client().screen.inv_block[WN_NECK] = 0;
        } else {
            client().screen.inv_block[WN_NECK] = 1;
        }
        if (client().world.pl.citem_p & PL_BODY) {
            client().screen.inv_block[WN_BODY] = 0;
        } else {
            client().screen.inv_block[WN_BODY] = 1;
        }
        if (client().world.pl.citem_p & PL_ARMS) {
            client().screen.inv_block[WN_ARMS] = 0;
        } else {
            client().screen.inv_block[WN_ARMS] = 1;
        }
        if (client().world.pl.citem_p & PL_BELT) {
            client().screen.inv_block[WN_BELT] = 0;
        } else {
            client().screen.inv_block[WN_BELT] = 1;
        }
        if (client().world.pl.citem_p & PL_LEGS) {
            client().screen.inv_block[WN_LEGS] = 0;
        } else {
            client().screen.inv_block[WN_LEGS] = 1;
        }
        if (client().world.pl.citem_p & PL_FEET) {
            client().screen.inv_block[WN_FEET] = 0;
        } else {
            client().screen.inv_block[WN_FEET] = 1;
        }
        if (client().world.pl.citem_p & PL_WEAPON) {
            client().screen.inv_block[WN_RHAND] = 0;
        } else {
            client().screen.inv_block[WN_RHAND] = 1;
        }
        if (client().world.pl.citem_p & PL_SHIELD) {
            client().screen.inv_block[WN_LHAND] = 0;
        } else {
            client().screen.inv_block[WN_LHAND] = 1;
        }
        if (client().world.pl.citem_p & PL_CLOAK) {
            client().screen.inv_block[WN_CLOAK] = 0;
        } else {
            client().screen.inv_block[WN_CLOAK] = 1;
        }
        if (client().world.pl.citem_p & PL_RING) {
            client().screen.inv_block[WN_LRING] = client().screen.inv_block[WN_RRING] = 0;
        } else {
            client().screen.inv_block[WN_LRING] = client().screen.inv_block[WN_RRING] = 1;
        }
    } else {
        for (n = 0; n < MAXWORN; n++) {
            client().screen.inv_block[n] = 0;
        }
    }
    if (client().world.pl.worn_p[WN_RHAND] & PL_TWOHAND) {
        client().screen.inv_block[WN_LHAND] = 1;
    }
}

int mouse_inventory(int x, int y, int mode)
{
    int nr, keys;
    int tx, ty, px, py;

    keys = 0;
    if (app().platform->key_down(VK_SHIFT)) {
        keys |= 1;
    }
    if (app().platform->key_down(VK_CONTROL)) {
        keys |= 2;
    }

    // money (the classic coin buttons; the modern layout has the purse)
    px = x - client().layout.panels[UI_MONEY].x;
    py = y - client().layout.panels[UI_MONEY].y;
    if (!client().layout.panels[UI_MONEY].w) {
        py = -1; /* none of the rows below */
    }
    if (py > 0 && py < 27) {
        if (px > 0 && px < 27) {
            if (mode == MS_LB_UP) {
                client().commands.inv(InvAction::TakeMoney, 1, client().input.selected_char);
            }
            if (mode == MS_RB_UP) {
                xlog(1, "1 silver coin.");
            }
            client().input.hightlight = HL_MONEY;
            client().input.hightlight_sub = 1;
            client().input.cursor_type = CT_TAKE;
            return 1;
        }
        if (px > 28 && px < 55) {
            if (mode == MS_LB_UP) {
                client().commands.inv(InvAction::TakeMoney, 10, client().input.selected_char);
            }
            if (mode == MS_RB_UP) {
                xlog(1, "10 silver coins.");
            }
            client().input.hightlight = HL_MONEY;
            client().input.hightlight_sub = 2;
            client().input.cursor_type = CT_TAKE;
            return 1;
        }
        if (px > 56 && px < 82) {
            if (mode == MS_LB_UP) {
                client().commands.inv(InvAction::TakeMoney, 100, client().input.selected_char);
            }
            if (mode == MS_RB_UP) {
                xlog(1, "1 gold coin.");
            }
            client().input.hightlight = HL_MONEY;
            client().input.hightlight_sub = 3;
            client().input.cursor_type = CT_TAKE;
            return 1;
        }
    }
    if (py > 29 && py < 55) {
        if (px > 0 && px < 27) {
            if (mode == MS_LB_UP) {
                client().commands.inv(InvAction::TakeMoney, 1000, client().input.selected_char);
            }
            if (mode == MS_RB_UP) {
                xlog(1, "10 gold coins.");
            }
            client().input.hightlight = HL_MONEY;
            client().input.hightlight_sub = 4;
            client().input.cursor_type = CT_TAKE;
            return 1;
        }
        if (px > 28 && px < 55) {
            if (mode == MS_LB_UP) {
                client().commands.inv(InvAction::TakeMoney, 10000, client().input.selected_char);
            }
            if (mode == MS_RB_UP) {
                xlog(1, "100 gold coins.");
            }
            client().input.hightlight = HL_MONEY;
            client().input.hightlight_sub = 5;
            client().input.cursor_type = CT_TAKE;
            return 1;
        }
        if (px > 56 && px < 82) {
            if (mode == MS_LB_UP) {
                client().commands.inv(InvAction::TakeMoney, 100000, client().input.selected_char);
            }
            if (mode == MS_RB_UP) {
                xlog(1, "1,000 gold coins.");
            }
            client().input.hightlight = HL_MONEY;
            client().input.hightlight_sub = 1;
            client().input.cursor_type = CT_TAKE;
            return 1;
        }
    }
    if (py > 56 && py < 83 && px > 0 && px < 27) {
        if (mode == MS_LB_UP) {
            client().commands.inv(InvAction::TakeMoney, 1000000, client().input.selected_char);
        }
        if (mode == MS_RB_UP) {
            xlog(1, "10,000 gold coins.");
        }
        client().input.hightlight = HL_MONEY;
        client().input.hightlight_sub = 2;
        client().input.cursor_type = CT_TAKE;
        return 1;
    }

    // backpack
    px = x - client().layout.panels[UI_INV].x;
    py = y - client().layout.panels[UI_INV].y;
    if (px > 0 && px < client().layout.inv_cols * 35 - 1 && py > 1 && py < client().layout.inv_rows * 35) {
        tx = px / 35;
        ty = (py - 1) / 35;

        nr = tx + ty * client().layout.inv_cols;
        if (keys == 1) {
            if (mode == MS_LB_UP) {
                client().commands.inv(InvAction::BackpackSwap, nr + client().screen.inv_pos,
                                      client().input.selected_char);
            } else if (mode == MS_RB_UP) {
                client().commands.inv_look(nr + client().screen.inv_pos, client().input.selected_char);
            }
            if (client().world.pl.item[nr + client().screen.inv_pos]) {
                if (client().world.pl.citem) {
                    client().input.cursor_type = CT_SWAP;
                } else {
                    client().input.cursor_type = CT_TAKE;
                }
            } else {
                if (client().world.pl.citem) {
                    client().input.cursor_type = CT_DROP;
                } else {
                    client().input.cursor_type = CT_NONE;
                }
            }
        } else if (keys == 0) {
            if (mode == MS_LB_UP) {
                client().commands.inv(InvAction::BackpackUse, nr + client().screen.inv_pos,
                                      client().input.selected_char);
            } else if (mode == MS_RB_UP) {
                client().commands.inv_look(nr + client().screen.inv_pos, client().input.selected_char);
            }
            if (client().world.pl.item[nr + client().screen.inv_pos]) {
                client().input.cursor_type = CT_USE;
            } else {
                client().input.cursor_type = CT_NONE;
            }
        } else {
            client().input.cursor_type = CT_NONE;
        }
        client().input.hightlight = HL_BACKPACK;
        client().input.hightlight_sub = nr + client().screen.inv_pos;
        return 1;
    }

    // worn (the layout knows where its slots are)
    if (ui_worn_slot(x, y, &tx, &ty)) {
        if (tx == 0 && ty == 2) // neck
        {
            if (keys == 1) {
                if (mode == MS_LB_UP) {
                    client().commands.inv(InvAction::WornSwap, 1, client().input.selected_char);
                } else if (mode == MS_RB_UP) {
                    client().commands.inv(InvAction::WornLook, 1, client().input.selected_char);
                }
                if (client().world.pl.worn[1]) {
                    if (client().world.pl.citem) {
                        client().input.cursor_type = CT_SWAP;
                    } else {
                        client().input.cursor_type = CT_TAKE;
                    }
                } else {
                    if (client().world.pl.citem) {
                        client().input.cursor_type = CT_DROP;
                    } else {
                        client().input.cursor_type = CT_NONE;
                    }
                }
            } else if (keys == 0) {
                if (mode == MS_LB_UP) {
                    client().commands.inv(InvAction::WornUse, 1, client().input.selected_char);
                } else if (mode == MS_RB_UP) {
                    client().commands.inv(InvAction::WornLook, 1, client().input.selected_char);
                }
                if (client().world.pl.worn[1]) {
                    client().input.cursor_type = CT_USE;
                } else {
                    client().input.cursor_type = CT_NONE;
                }
            } else {
                client().input.cursor_type = CT_NONE;
            }
            client().input.hightlight = HL_EQUIPMENT;
            client().input.hightlight_sub = 1;
            return 1;
        }
        if (tx == 0 && ty == 0) // head
        {
            if (keys == 1) {
                if (mode == MS_LB_UP) {
                    client().commands.inv(InvAction::WornSwap, 0, client().input.selected_char);
                } else if (mode == MS_RB_UP) {
                    client().commands.inv(InvAction::WornLook, 0, client().input.selected_char);
                }
                if (client().world.pl.worn[0]) {
                    if (client().world.pl.citem) {
                        client().input.cursor_type = CT_SWAP;
                    } else {
                        client().input.cursor_type = CT_TAKE;
                    }
                } else {
                    if (client().world.pl.citem) {
                        client().input.cursor_type = CT_DROP;
                    } else {
                        client().input.cursor_type = CT_NONE;
                    }
                }
            } else if (keys == 0) {
                if (mode == MS_LB_UP) {
                    client().commands.inv(InvAction::WornUse, 0, client().input.selected_char);
                } else if (mode == MS_RB_UP) {
                    client().commands.inv(InvAction::WornLook, 0, client().input.selected_char);
                }
                if (client().world.pl.worn[0]) {
                    client().input.cursor_type = CT_USE;
                } else {
                    client().input.cursor_type = CT_NONE;
                }
            } else {
                client().input.cursor_type = CT_NONE;
            }
            client().input.hightlight = HL_EQUIPMENT;
            client().input.hightlight_sub = 0;
            return 1;
        }
        if (tx == 1 && ty == 1) // arms
        {
            if (keys == 1) {
                if (mode == MS_LB_UP) {
                    client().commands.inv(InvAction::WornSwap, 3, client().input.selected_char);
                } else if (mode == MS_RB_UP) {
                    client().commands.inv(InvAction::WornLook, 3, client().input.selected_char);
                }
                if (client().world.pl.worn[3]) {
                    if (client().world.pl.citem) {
                        client().input.cursor_type = CT_SWAP;
                    } else {
                        client().input.cursor_type = CT_TAKE;
                    }
                } else {
                    if (client().world.pl.citem) {
                        client().input.cursor_type = CT_DROP;
                    } else {
                        client().input.cursor_type = CT_NONE;
                    }
                }
            } else if (keys == 0) {
                if (mode == MS_LB_UP) {
                    client().commands.inv(InvAction::WornUse, 3, client().input.selected_char);
                } else if (mode == MS_RB_UP) {
                    client().commands.inv(InvAction::WornLook, 3, client().input.selected_char);
                }
                if (client().world.pl.worn[3]) {
                    client().input.cursor_type = CT_USE;
                } else {
                    client().input.cursor_type = CT_NONE;
                }
            } else {
                client().input.cursor_type = CT_NONE;
            }
            client().input.hightlight = HL_EQUIPMENT;
            client().input.hightlight_sub = 3;
            return 1;
        }
        if (tx == 1 && ty == 3) // lhand
        {
            if (keys == 1) {
                if (mode == MS_LB_UP) {
                    client().commands.inv(InvAction::WornSwap, 7, client().input.selected_char);
                } else if (mode == MS_RB_UP) {
                    client().commands.inv(InvAction::WornLook, 7, client().input.selected_char);
                }
                if (client().world.pl.worn[7]) {
                    if (client().world.pl.citem) {
                        client().input.cursor_type = CT_SWAP;
                    } else {
                        client().input.cursor_type = CT_TAKE;
                    }
                } else {
                    if (client().world.pl.citem) {
                        client().input.cursor_type = CT_DROP;
                    } else {
                        client().input.cursor_type = CT_NONE;
                    }
                }
            } else if (keys == 0) {
                if (mode == MS_LB_UP) {
                    client().commands.inv(InvAction::WornUse, 7, client().input.selected_char);
                } else if (mode == MS_RB_UP) {
                    client().commands.inv(InvAction::WornLook, 7, client().input.selected_char);
                }
                if (client().world.pl.worn[7]) {
                    client().input.cursor_type = CT_USE;
                } else {
                    client().input.cursor_type = CT_NONE;
                }
            } else {
                client().input.cursor_type = CT_NONE;
            }
            client().input.hightlight = HL_EQUIPMENT;
            client().input.hightlight_sub = 7;
            return 1;
        }
        if (tx == 0 && ty == 4) // lring
        {
            if (keys == 1) {
                if (mode == MS_LB_UP) {
                    client().commands.inv(InvAction::WornSwap, 11, client().input.selected_char);
                } else if (mode == MS_RB_UP) {
                    client().commands.inv(InvAction::WornLook, 11, client().input.selected_char);
                }
                if (client().world.pl.worn[11]) {
                    if (client().world.pl.citem) {
                        client().input.cursor_type = CT_SWAP;
                    } else {
                        client().input.cursor_type = CT_TAKE;
                    }
                } else {
                    if (client().world.pl.citem) {
                        client().input.cursor_type = CT_DROP;
                    } else {
                        client().input.cursor_type = CT_NONE;
                    }
                }
            } else if (keys == 0) {
                if (mode == MS_LB_UP) {
                    client().commands.inv(InvAction::WornUse, 11, client().input.selected_char);
                } else if (mode == MS_RB_UP) {
                    client().commands.inv(InvAction::WornLook, 11, client().input.selected_char);
                }
                if (client().world.pl.worn[11]) {
                    client().input.cursor_type = CT_USE;
                } else {
                    client().input.cursor_type = CT_NONE;
                }
            } else {
                client().input.cursor_type = CT_NONE;
            }
            client().input.hightlight = HL_EQUIPMENT;
            client().input.hightlight_sub = 11;
            return 1;
        }
        if (tx == 1 && ty == 4) // rring
        {
            if (keys == 1) {
                if (mode == MS_LB_UP) {
                    client().commands.inv(InvAction::WornSwap, 10, client().input.selected_char);
                } else if (mode == MS_RB_UP) {
                    client().commands.inv(InvAction::WornLook, 10, client().input.selected_char);
                }
                if (client().world.pl.worn[10]) {
                    if (client().world.pl.citem) {
                        client().input.cursor_type = CT_SWAP;
                    } else {
                        client().input.cursor_type = CT_TAKE;
                    }
                } else {
                    if (client().world.pl.citem) {
                        client().input.cursor_type = CT_DROP;
                    } else {
                        client().input.cursor_type = CT_NONE;
                    }
                }
            } else if (keys == 0) {
                if (mode == MS_LB_UP) {
                    client().commands.inv(InvAction::WornUse, 10, client().input.selected_char);
                } else if (mode == MS_RB_UP) {
                    client().commands.inv(InvAction::WornLook, 10, client().input.selected_char);
                }
                if (client().world.pl.worn[11]) {
                    client().input.cursor_type = CT_USE;
                } else {
                    client().input.cursor_type = CT_NONE;
                }
            } else {
                client().input.cursor_type = CT_NONE;
            }
            client().input.hightlight = HL_EQUIPMENT;
            client().input.hightlight_sub = 10;
            return 1;
        }
        if (tx == 0 && ty == 5) // legs
        {
            if (keys == 1) {
                if (mode == MS_LB_UP) {
                    client().commands.inv(InvAction::WornSwap, 5, client().input.selected_char);
                } else if (mode == MS_RB_UP) {
                    client().commands.inv(InvAction::WornLook, 5, client().input.selected_char);
                }
                if (client().world.pl.worn[5]) {
                    if (client().world.pl.citem) {
                        client().input.cursor_type = CT_SWAP;
                    } else {
                        client().input.cursor_type = CT_TAKE;
                    }
                } else {
                    if (client().world.pl.citem) {
                        client().input.cursor_type = CT_DROP;
                    } else {
                        client().input.cursor_type = CT_NONE;
                    }
                }
            } else if (keys == 0) {
                if (mode == MS_LB_UP) {
                    client().commands.inv(InvAction::WornUse, 5, client().input.selected_char);
                } else if (mode == MS_RB_UP) {
                    client().commands.inv(InvAction::WornLook, 5, client().input.selected_char);
                }
                if (client().world.pl.worn[5]) {
                    client().input.cursor_type = CT_USE;
                } else {
                    client().input.cursor_type = CT_NONE;
                }
            } else {
                client().input.cursor_type = CT_NONE;
            }
            client().input.hightlight = HL_EQUIPMENT;
            client().input.hightlight_sub = 5;
            return 1;
        }
        if (tx == 1 && ty == 5) // feet
        {
            if (keys == 1) {
                if (mode == MS_LB_UP) {
                    client().commands.inv(InvAction::WornSwap, 6, client().input.selected_char);
                } else if (mode == MS_RB_UP) {
                    client().commands.inv(InvAction::WornLook, 6, client().input.selected_char);
                }
                if (client().world.pl.worn[6]) {
                    if (client().world.pl.citem) {
                        client().input.cursor_type = CT_SWAP;
                    } else {
                        client().input.cursor_type = CT_TAKE;
                    }
                } else {
                    if (client().world.pl.citem) {
                        client().input.cursor_type = CT_DROP;
                    } else {
                        client().input.cursor_type = CT_NONE;
                    }
                }
            } else if (keys == 0) {
                if (mode == MS_LB_UP) {
                    client().commands.inv(InvAction::WornUse, 6, client().input.selected_char);
                } else if (mode == MS_RB_UP) {
                    client().commands.inv(InvAction::WornLook, 6, client().input.selected_char);
                }
                if (client().world.pl.worn[6]) {
                    client().input.cursor_type = CT_USE;
                } else {
                    client().input.cursor_type = CT_NONE;
                }
            } else {
                client().input.cursor_type = CT_NONE;
            }
            client().input.hightlight = HL_EQUIPMENT;
            client().input.hightlight_sub = 6;
            return 1;
        }
        if (tx == 1 && ty == 0) // cloak
        {
            if (keys == 1) {
                if (mode == MS_LB_UP) {
                    client().commands.inv(InvAction::WornSwap, 9, client().input.selected_char);
                } else if (mode == MS_RB_UP) {
                    client().commands.inv(InvAction::WornLook, 9, client().input.selected_char);
                }
                if (client().world.pl.worn[9]) {
                    if (client().world.pl.citem) {
                        client().input.cursor_type = CT_SWAP;
                    } else {
                        client().input.cursor_type = CT_TAKE;
                    }
                } else {
                    if (client().world.pl.citem) {
                        client().input.cursor_type = CT_DROP;
                    } else {
                        client().input.cursor_type = CT_NONE;
                    }
                }
            } else if (keys == 0) {
                if (mode == MS_LB_UP) {
                    client().commands.inv(InvAction::WornUse, 9, client().input.selected_char);
                } else if (mode == MS_RB_UP) {
                    client().commands.inv(InvAction::WornLook, 9, client().input.selected_char);
                }
                if (client().world.pl.worn[9]) {
                    client().input.cursor_type = CT_USE;
                } else {
                    client().input.cursor_type = CT_NONE;
                }
            } else {
                client().input.cursor_type = CT_NONE;
            }
            client().input.hightlight = HL_EQUIPMENT;
            client().input.hightlight_sub = 9;
            return 1;
        }
        if (tx == 0 && ty == 3) // rhand
        {
            if (keys == 1) {
                if (mode == MS_LB_UP) {
                    client().commands.inv(InvAction::WornSwap, 8, client().input.selected_char);
                } else if (mode == MS_RB_UP) {
                    client().commands.inv(InvAction::WornLook, 8, client().input.selected_char);
                }
                if (client().world.pl.worn[8]) {
                    if (client().world.pl.citem) {
                        client().input.cursor_type = CT_SWAP;
                    } else {
                        client().input.cursor_type = CT_TAKE;
                    }
                } else {
                    if (client().world.pl.citem) {
                        client().input.cursor_type = CT_DROP;
                    } else {
                        client().input.cursor_type = CT_NONE;
                    }
                }
            } else if (keys == 0) {
                if (mode == MS_LB_UP) {
                    client().commands.inv(InvAction::WornUse, 8, client().input.selected_char);
                } else if (mode == MS_RB_UP) {
                    client().commands.inv(InvAction::WornLook, 8, client().input.selected_char);
                }
                if (client().world.pl.worn[8]) {
                    client().input.cursor_type = CT_USE;
                } else {
                    client().input.cursor_type = CT_NONE;
                }
            } else {
                client().input.cursor_type = CT_NONE;
            }
            client().input.hightlight = HL_EQUIPMENT;
            client().input.hightlight_sub = 8;
            return 1;
        }
        if (tx == 1 && ty == 2) // belt
        {
            if (keys == 1) {
                if (mode == MS_LB_UP) {
                    client().commands.inv(InvAction::WornSwap, 4, client().input.selected_char);
                } else if (mode == MS_RB_UP) {
                    client().commands.inv(InvAction::WornLook, 4, client().input.selected_char);
                }
                if (client().world.pl.worn[4]) {
                    if (client().world.pl.citem) {
                        client().input.cursor_type = CT_SWAP;
                    } else {
                        client().input.cursor_type = CT_TAKE;
                    }
                } else {
                    if (client().world.pl.citem) {
                        client().input.cursor_type = CT_DROP;
                    } else {
                        client().input.cursor_type = CT_NONE;
                    }
                }
            } else if (keys == 0) {
                if (mode == MS_LB_UP) {
                    client().commands.inv(InvAction::WornUse, 4, client().input.selected_char);
                } else if (mode == MS_RB_UP) {
                    client().commands.inv(InvAction::WornLook, 4, client().input.selected_char);
                }
                if (client().world.pl.worn[4]) {
                    client().input.cursor_type = CT_USE;
                } else {
                    client().input.cursor_type = CT_NONE;
                }
            } else {
                client().input.cursor_type = CT_NONE;
            }
            client().input.hightlight = HL_EQUIPMENT;
            client().input.hightlight_sub = 4;
            return 1;
        }
        if (tx == 0 && ty == 1) // body
        {
            if (keys == 1) {
                if (mode == MS_LB_UP) {
                    client().commands.inv(InvAction::WornSwap, 2, client().input.selected_char);
                } else if (mode == MS_RB_UP) {
                    client().commands.inv(InvAction::WornLook, 2, client().input.selected_char);
                }
                if (client().world.pl.worn[2]) {
                    if (client().world.pl.citem) {
                        client().input.cursor_type = CT_SWAP;
                    } else {
                        client().input.cursor_type = CT_TAKE;
                    }
                } else {
                    if (client().world.pl.citem) {
                        client().input.cursor_type = CT_DROP;
                    } else {
                        client().input.cursor_type = CT_NONE;
                    }
                }
            } else if (keys == 0) {
                if (mode == MS_LB_UP) {
                    client().commands.inv(InvAction::WornUse, 2, client().input.selected_char);
                } else if (mode == MS_RB_UP) {
                    client().commands.inv(InvAction::WornLook, 2, client().input.selected_char);
                }
                if (client().world.pl.worn[2]) {
                    client().input.cursor_type = CT_USE;
                } else {
                    client().input.cursor_type = CT_NONE;
                }
            } else {
                client().input.cursor_type = CT_NONE;
            }
            client().input.hightlight = HL_EQUIPMENT;
            client().input.hightlight_sub = 2;
            return 1;
        }
    }

    return 0;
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

int _mouse_statbox(int x, int y, int state)
{
    int n, m;

    x -= client().layout.panels[UI_STATS].x;
    y -= client().layout.panels[UI_STATS].y;

    // update:
    if (x > 109 && y > ui_row_top(8 + client().layout.skill_rows) && x < 158 + client().layout.stat_wide &&
        y < ui_row_top(8 + client().layout.skill_rows) + 12) {
        client().input.hightlight = HL_STATBOX;
        client().input.hightlight_sub = 0;
        if (state == MS_RB_UP) {
            xlog(1, "Make the changes permanent");
        }
        if (state != MS_LB_UP) {
            return 1;
        }

        client().screen.stat_points_used = 0;

        for (n = 0; n < 108; n++) {
            if (client().screen.stat_raised[n]) {
                if (n > 7) {
                    m = sorted_skill(n - 8).nr + 8;
                } else {
                    m = n;
                }
                client().commands.stat(m, client().screen.stat_raised[n]);
            }
            client().screen.stat_raised[n] = 0;
        }
        return 1;
    }

    if (x < 133) {
        return 0;
    }
    if (x > 157) {
        return 0;
    }
    if (y < 2) {
        return 0;
    }
    if (y > ui_row_top(8 + client().layout.skill_rows) - 3) {
        return 0;
    }

    n = ui_row_at(y); /* -1 between the sections */
    if (n < 0) {
        return 0;
    }

    client().input.hightlight = HL_STATBOX;
    client().input.hightlight_sub = n;

    if (x < 145) // raise
    {
        if (state == MS_RB_UP) {
            if (n < 5) {
                xlog(1, "Raise %s.", at_name[n]);
            } else if (n == 5) {
                xlog(1, "Raise Hitpoints.");
            } else if (n == 6) {
                xlog(1, "Raise Endurance.");
            } else if (n == 7) {
                xlog(1, "Raise Mana.");
            } else {
                xlog(1, "Raise %s.", sorted_skill(n - 8 + client().screen.skill_pos).name);
            }
            return 1;
        }
        if (state != MS_LB_UP) {
            return 1;
        }

        if (n < 5) {
            if (attrib_needed(n, client().world.pl.attrib[n][0] + client().screen.stat_raised[n]) >
                client().world.pl.points - client().screen.stat_points_used) {
                return 1;
            }
            client().screen.stat_points_used +=
                    attrib_needed(n, client().world.pl.attrib[n][0] + client().screen.stat_raised[n]);
            client().screen.stat_raised[n]++;
            return 1;
        } else if (n == 5) {
            if (hp_needed(client().world.pl.hp[0] + client().screen.stat_raised[n]) >
                client().world.pl.points - client().screen.stat_points_used) {
                return 1;
            }
            client().screen.stat_points_used += hp_needed(client().world.pl.hp[0] + client().screen.stat_raised[n]);
            client().screen.stat_raised[n]++;
            return 1;
        } else if (n == 6) {
            if (end_needed(client().world.pl.end[0] + client().screen.stat_raised[n]) >
                client().world.pl.points - client().screen.stat_points_used) {
                return 1;
            }
            client().screen.stat_points_used += end_needed(client().world.pl.end[0] + client().screen.stat_raised[n]);
            client().screen.stat_raised[n]++;
            return 1;
        } else if (n == 7) {
            if (mana_needed(client().world.pl.mana[0] + client().screen.stat_raised[n]) >
                client().world.pl.points - client().screen.stat_points_used) {
                return 1;
            }
            client().screen.stat_points_used += mana_needed(client().world.pl.mana[0] + client().screen.stat_raised[n]);
            client().screen.stat_raised[n]++;
            return 1;
        } else {
            m = sorted_skill(n - 8 + client().screen.skill_pos).nr;
            if (skill_needed(m, client().world.pl.skill[m][0] +
                                        client().screen.stat_raised[n + client().screen.skill_pos]) >
                client().world.pl.points - client().screen.stat_points_used) {
                return 1;
            }
            client().screen.stat_points_used += skill_needed(
                    m, client().world.pl.skill[m][0] + client().screen.stat_raised[n + client().screen.skill_pos]);
            client().screen.stat_raised[n + client().screen.skill_pos]++;
            return 1;
        }
    } else // lower
    {
        if (state == MS_RB_UP) {
            if (n < 5) {
                xlog(1, "Lower %s.", at_name[n]);
            } else if (n == 5) {
                xlog(1, "Lower Hitpoints.");
            } else if (n == 6) {
                xlog(1, "Lower Endurance.");
            } else if (n == 7) {
                xlog(1, "Lower Mana.");
            } else {
                xlog(1, "Lower %s.", sorted_skill(n - 8 + client().screen.skill_pos).name);
            }
            return 1;
        }
        if (state != MS_LB_UP) {
            return 1;
        }

        if (n < 5) {
            if (!client().screen.stat_raised[n]) {
                return 1;
            }
            client().screen.stat_raised[n]--;
            client().screen.stat_points_used -=
                    attrib_needed(n, client().world.pl.attrib[n][0] + client().screen.stat_raised[n]);
            return 1;
        } else if (n == 5) {
            if (!client().screen.stat_raised[n]) {
                return 1;
            }
            client().screen.stat_raised[n]--;
            client().screen.stat_points_used -= hp_needed(client().world.pl.hp[0] + client().screen.stat_raised[n]);
            return 1;
        } else if (n == 6) {
            if (!client().screen.stat_raised[n]) {
                return 1;
            }
            client().screen.stat_raised[n]--;
            client().screen.stat_points_used -= end_needed(client().world.pl.end[0] + client().screen.stat_raised[n]);
            return 1;
        } else if (n == 7) {
            if (!client().screen.stat_raised[n]) {
                return 1;
            }
            client().screen.stat_raised[n]--;
            client().screen.stat_points_used -= mana_needed(client().world.pl.mana[0] + client().screen.stat_raised[n]);
            return 1;
        } else {
            if (!client().screen.stat_raised[n + client().screen.skill_pos]) {
                return 1;
            }
            m = sorted_skill(n - 8 + client().screen.skill_pos).nr;
            client().screen.stat_raised[n + client().screen.skill_pos]--;
            client().screen.stat_points_used -= skill_needed(
                    m, client().world.pl.skill[m][0] + client().screen.stat_raised[n + client().screen.skill_pos]);
            return 1;
        }
    }
}

int mouse_statbox(int x, int y, int state)
{
    int n, m, keys, ret;

    keys = 0;
    if (app().platform->key_down(VK_SHIFT)) {
        keys |= 1;
    }
    if (app().platform->key_down(VK_CONTROL)) {
        keys |= 2;
    }

    if (state == MS_LB_UP) {
        if (keys & 2) {
            m = 90;
        } else if (keys & 1) {
            m = 10;
        } else {
            m = 1;
        }
    } else {
        m = 1;
    }

    for (n = 0; n < m; n++) {
        ret = _mouse_statbox(x, y, state);
    }

    return ret;
}

int mouse_statbox2(int x, int y, int state)
{
    int n;

    x -= client().layout.panels[UI_STATS].x;
    y -= client().layout.panels[UI_STATS].y;

    if (x < 2) {
        return 0;
    }
    if (x > 108) {
        return 0;
    }
    if (y < 114) {
        return 0;
    }
    if (y > ui_row_top(8 + client().layout.skill_rows) - 3) {
        return 0;
    }

    n = ui_row_at(y) - 8;
    if (n < 0) {
        return 0;
    }

    client().input.hightlight = HL_STATBOX2;
    client().input.hightlight_sub = n;

    if (state == MS_RB_UP) {
        if (client().world.pl.skill[sorted_skill(n + client().screen.skill_pos).nr][0]) {
            xlog(1, "%s", sorted_skill(n + client().screen.skill_pos).desc);
            client().input.last_skill = n + client().screen.skill_pos;
        }
    } else if (state == MS_LB_UP) {
        /* the last field is the spell level of the original's level picker,
           which it had disabled: always 1 */
        client().commands.skill(sorted_skill(n + client().screen.skill_pos).nr, client().input.selected_char, 1);
    }
    return 1;
}

void mouse_mapbox(int x, int y, int state)
{
    int tx, ty, m, keys;

    x += 176 - 16;
    y += 8;

    tx = 2 * y + x - (client().layout.view_y * 2) - client().layout.view_x + ((TILEX - 34) / 2 * 32);
    ty = x - 2 * y + (client().layout.view_y * 2) - client().layout.view_x + ((TILEX - 34) / 2 * 32);
    ;

    if (tx < client().layout.map_x0 * 32 + 12 || tx > client().layout.map_x1 * 32 + 20 ||
        ty < client().layout.map_y0 * 32 + 12 || ty > client().layout.map_y1 * 32 + 20) {
        if (state == MS_LB_UP) {
            tx /= 32;
            ty /= 32;

            if (ty == 17 && (tx == 2 || tx == 3)) {
                client().input.xmove = 1;
            }
            if (tx == 17 && (ty == 6 || ty == 7)) {
                client().input.xmove = 2;
            }
            if (ty == 17 && (tx == 27 || tx == 28)) {
                client().input.xmove = 3;
            }
            if (tx == 17 && (ty == 31 || ty == 32)) {
                client().input.xmove = 4;
            }
        }
        return;
    }

    tx = tx / 32;
    ty = ty / 32;

    client().screen.tile_x = -1;
    client().screen.tile_y = -1;
    client().screen.tile_type = -1;
    if (tx < client().layout.map_x0 || tx > client().layout.map_x1) {
        return;
    }
    if (ty < client().layout.map_y0 || ty > client().layout.map_y1) {
        return;
    }

    m = tx + ty * TILEX;

    //  xlog("light=%d",map[m].light);
    //  xlog("ch_sprite=%d, nr=%d, id=%d",map[m].ch_sprite,map[m].ch_nr,map[m].ch_id);

    if (client().world.pl.citem == 46) // build
    {
        if (state == MS_RB_UP) {
            client().input.xmove = 0;
            client().commands.drop(client().world.map[m].x, client().world.map[m].y);
        }
        if (state == MS_LB_UP) {
            client().input.xmove = 0;
            client().commands.pickup(client().world.map[m].x, client().world.map[m].y);
        }
        client().screen.tile_type = 0;
        client().screen.tile_x = tx;
        client().screen.tile_y = ty;
        client().input.hightlight = HL_MAP;
        return;
    }

    keys = 0;
    if (app().platform->key_down(VK_SHIFT)) {
        keys |= 1;
    }
    if (app().platform->key_down(VK_CONTROL)) {
        keys |= 2;
    }
    if (app().platform->key_down(VK_MENU)) {
        keys |= 4;
    }

    if (keys == 0) {
        client().screen.tile_x = tx;
        client().screen.tile_y = ty;
        client().screen.tile_type = 0;

        if (state == MS_RB_UP) {
            client().input.xmove = 0;
            client().commands.turn(client().world.map[m].x, client().world.map[m].y);
        }
        if (state == MS_LB_UP) {
            client().input.xmove = 0;
            client().commands.move(client().world.map[m].x, client().world.map[m].y);
        }
        client().input.hightlight = HL_MAP;
        client().input.cursor_type = CT_WALK;
        return;
    }

    if (keys == 1) {
        if (client().world.pl.citem) {
            client().input.hightlight = HL_MAP;
            client().input.cursor_type = CT_DROP;
        } else if (client().world.map[m].flags & ISITEM) {
            ;
        } else if (client().world.map[m + 1 - TILEX].flags & ISITEM) {
            tx++;
            ty--;
        } else if (client().world.map[m + 2 - 2 * TILEX].flags & ISITEM) {
            tx += 2;
            ty -= 2;
        } else if (client().world.map[m + 1].flags & ISITEM) {
            tx++;
        } else if (client().world.map[m + TILEX].flags & ISITEM) {
            ty++;
        } else if (client().world.map[m - 1].flags & ISITEM) {
            tx--;
        } else if (client().world.map[m - TILEX].flags & ISITEM) {
            ty--;
        } else if (client().world.map[m + 1 + TILEX].flags & ISITEM) {
            tx++;
            ty++;
        } else if (client().world.map[m - 1 + TILEX].flags & ISITEM) {
            tx--;
            ty++;
        } else if (client().world.map[m - 1 - TILEX].flags & ISITEM) {
            tx--;
            ty--;
        } else if (client().world.map[m + 2].flags & ISITEM) {
            tx += 2;
        } else if (client().world.map[m + 2 * TILEX].flags & ISITEM) {
            ty += 2;
        } else if (client().world.map[m - 2].flags & ISITEM) {
            tx -= 2;
        } else if (client().world.map[m - 2 * TILEX].flags & ISITEM) {
            ty -= 2;
        } else if (client().world.map[m + 1 + 2 * TILEX].flags & ISITEM) {
            tx++;
            ty += 2;
        } else if (client().world.map[m - 1 + 2 * TILEX].flags & ISITEM) {
            tx--;
            ty += 2;
        } else if (client().world.map[m + 1 - 2 * TILEX].flags & ISITEM) {
            tx++;
            ty -= 2;
        } else if (client().world.map[m - 1 - 2 * TILEX].flags & ISITEM) {
            tx--;
            ty -= 2;
        } else if (client().world.map[m + 2 + 1 * TILEX].flags & ISITEM) {
            tx += 2;
            ty++;
        } else if (client().world.map[m - 2 + 1 * TILEX].flags & ISITEM) {
            tx -= 2;
            ty++;
        } else if (client().world.map[m + 2 - 1 * TILEX].flags & ISITEM) {
            tx += 2;
            ty--;
        } else if (client().world.map[m - 2 - 1 * TILEX].flags & ISITEM) {
            tx -= 2;
            ty--;
        } else if (client().world.map[m + 2 + 2 * TILEX].flags & ISITEM) {
            tx += 2;
            ty += 2;
        } else if (client().world.map[m - 2 + 2 * TILEX].flags & ISITEM) {
            tx -= 2;
            ty += 2;
        } else if (client().world.map[m - 2 - 2 * TILEX].flags & ISITEM) {
            tx -= 2;
            ty -= 2;
        }

        m = tx + ty * TILEX;
        client().screen.tile_x = tx;
        client().screen.tile_y = ty;

        if (client().world.pl.citem && client().world.map[m].flags & ISITEM) {
            if (client().world.map[m].flags & ISUSABLE) {
                client().input.cursor_type = CT_USE;
            } else {
                client().input.cursor_type = CT_NONE;
            }
        } else if (client().world.map[m].flags & ISITEM) {
            client().input.hightlight = HL_MAP;
            if (client().world.map[m].flags & ISUSABLE) {
                client().input.cursor_type = CT_USE;
            } else {
                client().input.cursor_type = CT_TAKE;
            }
        }

        if (client().world.pl.citem && !(client().world.map[m].flags & ISITEM)) {
            if (state == MS_LB_UP) {
                client().input.xmove = 0;
                client().commands.drop(client().world.map[m].x, client().world.map[m].y);
            }
            client().screen.tile_type = 0;
        }
        if (client().world.map[m].flags & ISITEM) {
            if (state == MS_LB_UP) {
                if (client().world.map[m].flags & ISUSABLE) {
                    client().input.xmove = 0;
                    client().commands.use(client().world.map[m].x, client().world.map[m].y);
                    client().screen.noshop = 0;
                } else {
                    client().input.xmove = 0;
                    client().commands.pickup(client().world.map[m].x, client().world.map[m].y);
                }
            }
            if (state == MS_RB_UP) {
                client().input.xmove = 0;
                client().commands.look_item(client().world.map[m].x, client().world.map[m].y);
            }
            client().screen.tile_type = 1;
        }
        return;
    }

    if (keys == 2) {
        if (client().world.map[m].flags & ISCHAR) {
            client().input.hightlight = HL_MAP;
        } else if (client().world.map[m + 1 - TILEX].flags & ISCHAR) {
            tx++;
            ty--;
            client().input.hightlight = HL_MAP;
        } else if (client().world.map[m + 2 - 2 * TILEX].flags & ISCHAR) {
            tx += 2;
            ty -= 2;
            client().input.hightlight = HL_MAP;
        } else if (client().world.map[m + 1].flags & ISCHAR) {
            tx++;
            client().input.hightlight = HL_MAP;
        } else if (client().world.map[m + TILEX].flags & ISCHAR) {
            ty++;
            client().input.hightlight = HL_MAP;
        } else if (client().world.map[m - 1].flags & ISCHAR) {
            tx--;
            client().input.hightlight = HL_MAP;
        } else if (client().world.map[m - TILEX].flags & ISCHAR) {
            ty--;
            client().input.hightlight = HL_MAP;
        } else if (client().world.map[m + 1 + TILEX].flags & ISCHAR) {
            tx++;
            ty++;
            client().input.hightlight = HL_MAP;
        } else if (client().world.map[m - 1 + TILEX].flags & ISCHAR) {
            tx--;
            ty++;
            client().input.hightlight = HL_MAP;
        } else if (client().world.map[m - 1 - TILEX].flags & ISCHAR) {
            tx--;
            ty--;
            client().input.hightlight = HL_MAP;
        } else if (client().world.map[m + 2].flags & ISCHAR) {
            tx += 2;
            client().input.hightlight = HL_MAP;
        } else if (client().world.map[m + 2 * TILEX].flags & ISCHAR) {
            ty += 2;
            client().input.hightlight = HL_MAP;
        } else if (client().world.map[m - 2].flags & ISCHAR) {
            tx -= 2;
            client().input.hightlight = HL_MAP;
        } else if (client().world.map[m - 2 * TILEX].flags & ISCHAR) {
            ty -= 2;
            client().input.hightlight = HL_MAP;
        } else if (client().world.map[m + 1 + 2 * TILEX].flags & ISCHAR) {
            tx++;
            ty += 2;
            client().input.hightlight = HL_MAP;
        } else if (client().world.map[m - 1 + 2 * TILEX].flags & ISCHAR) {
            tx--;
            ty += 2;
            client().input.hightlight = HL_MAP;
        } else if (client().world.map[m + 1 - 2 * TILEX].flags & ISCHAR) {
            tx++;
            ty -= 2;
            client().input.hightlight = HL_MAP;
        } else if (client().world.map[m - 1 - 2 * TILEX].flags & ISCHAR) {
            tx--;
            ty -= 2;
            client().input.hightlight = HL_MAP;
        } else if (client().world.map[m + 2 + 1 * TILEX].flags & ISCHAR) {
            tx += 2;
            ty++;
            client().input.hightlight = HL_MAP;
        } else if (client().world.map[m - 2 + 1 * TILEX].flags & ISCHAR) {
            tx -= 2;
            ty++;
            client().input.hightlight = HL_MAP;
        } else if (client().world.map[m + 2 - 1 * TILEX].flags & ISCHAR) {
            tx += 2;
            ty--;
            client().input.hightlight = HL_MAP;
        } else if (client().world.map[m - 2 - 1 * TILEX].flags & ISCHAR) {
            tx -= 2;
            ty--;
            client().input.hightlight = HL_MAP;
        } else if (client().world.map[m + 2 + 2 * TILEX].flags & ISCHAR) {
            tx += 2;
            ty += 2;
            client().input.hightlight = HL_MAP;
        } else if (client().world.map[m - 2 + 2 * TILEX].flags & ISCHAR) {
            tx -= 2;
            ty += 2;
            client().input.hightlight = HL_MAP;
        } else if (client().world.map[m - 2 - 2 * TILEX].flags & ISCHAR) {
            tx -= 2;
            ty -= 2;
            client().input.hightlight = HL_MAP;
        }

        m = tx + ty * TILEX;
        client().screen.tile_x = tx;
        client().screen.tile_y = ty;

        if (client().world.map[m].flags & ISCHAR) {
            if (client().world.pl.citem) {
                client().input.cursor_type = CT_GIVE;
            } else {
                client().input.cursor_type = CT_HIT;
            }
        }

        if (client().world.map[m].flags & ISCHAR) {
            if (client().world.pl.citem && state == MS_LB_UP) {
                client().input.xmove = 0;
                client().commands.give(client().world.map[m].ch_nr);
            } else if (state == MS_LB_UP) {
                client().input.xmove = 0;
                client().commands.attack(client().world.map[m].ch_nr);
            } else if (state == MS_RB_UP) {
                client().input.xmove = 0;
                client().commands.look(client().world.map[m].ch_nr);
                client().screen.noshop = 0;
            }
            client().screen.tile_type = 2;
        }
    }

    if (keys == 4) {
        if (client().world.map[m].flags & ISCHAR) {
            client().input.hightlight = HL_MAP;
        } else if (client().world.map[m + 1 - TILEX].flags & ISCHAR) {
            tx++;
            ty--;
            client().input.hightlight = HL_MAP;
        } else if (client().world.map[m + 2 - 2 * TILEX].flags & ISCHAR) {
            tx += 2;
            ty -= 2;
            client().input.hightlight = HL_MAP;
        } else if (client().world.map[m + 1].flags & ISCHAR) {
            tx++;
            client().input.hightlight = HL_MAP;
        } else if (client().world.map[m + TILEX].flags & ISCHAR) {
            ty++;
            client().input.hightlight = HL_MAP;
        } else if (client().world.map[m - 1].flags & ISCHAR) {
            tx--;
            client().input.hightlight = HL_MAP;
        } else if (client().world.map[m - TILEX].flags & ISCHAR) {
            ty--;
            client().input.hightlight = HL_MAP;
        } else if (client().world.map[m + 1 + TILEX].flags & ISCHAR) {
            tx++;
            ty++;
            client().input.hightlight = HL_MAP;
        } else if (client().world.map[m - 1 + TILEX].flags & ISCHAR) {
            tx--;
            ty++;
            client().input.hightlight = HL_MAP;
        } else if (client().world.map[m - 1 - TILEX].flags & ISCHAR) {
            tx--;
            ty--;
            client().input.hightlight = HL_MAP;
        } else if (client().world.map[m + 2].flags & ISCHAR) {
            tx += 2;
            client().input.hightlight = HL_MAP;
        } else if (client().world.map[m + 2 * TILEX].flags & ISCHAR) {
            ty += 2;
            client().input.hightlight = HL_MAP;
        } else if (client().world.map[m - 2].flags & ISCHAR) {
            tx -= 2;
            client().input.hightlight = HL_MAP;
        } else if (client().world.map[m - 2 * TILEX].flags & ISCHAR) {
            ty -= 2;
            client().input.hightlight = HL_MAP;
        } else if (client().world.map[m + 1 + 2 * TILEX].flags & ISCHAR) {
            tx++;
            ty += 2;
            client().input.hightlight = HL_MAP;
        } else if (client().world.map[m - 1 + 2 * TILEX].flags & ISCHAR) {
            tx--;
            ty += 2;
            client().input.hightlight = HL_MAP;
        } else if (client().world.map[m + 1 - 2 * TILEX].flags & ISCHAR) {
            tx++;
            ty -= 2;
            client().input.hightlight = HL_MAP;
        } else if (client().world.map[m - 1 - 2 * TILEX].flags & ISCHAR) {
            tx--;
            ty -= 2;
            client().input.hightlight = HL_MAP;
        } else if (client().world.map[m + 2 + 1 * TILEX].flags & ISCHAR) {
            tx += 2;
            ty++;
            client().input.hightlight = HL_MAP;
        } else if (client().world.map[m - 2 + 1 * TILEX].flags & ISCHAR) {
            tx -= 2;
            ty++;
            client().input.hightlight = HL_MAP;
        } else if (client().world.map[m + 2 - 1 * TILEX].flags & ISCHAR) {
            tx += 2;
            ty--;
            client().input.hightlight = HL_MAP;
        } else if (client().world.map[m - 2 - 1 * TILEX].flags & ISCHAR) {
            tx -= 2;
            ty--;
            client().input.hightlight = HL_MAP;
        } else if (client().world.map[m + 2 + 2 * TILEX].flags & ISCHAR) {
            tx += 2;
            ty += 2;
            client().input.hightlight = HL_MAP;
        } else if (client().world.map[m - 2 + 2 * TILEX].flags & ISCHAR) {
            tx -= 2;
            ty += 2;
            client().input.hightlight = HL_MAP;
        } else if (client().world.map[m - 2 - 2 * TILEX].flags & ISCHAR) {
            tx -= 2;
            ty -= 2;
            client().input.hightlight = HL_MAP;
        }

        m = tx + ty * TILEX;
        client().screen.tile_x = tx;
        client().screen.tile_y = ty;

        if (client().world.map[m].flags & ISCHAR) {
            client().input.cursor_type = CT_SEL;
            if (state == MS_LB_UP) {
                client().input.xmove = 0;
                if (client().input.selected_char == client().world.map[m].ch_nr) {
                    client().input.selected_char = 0;
                } else {
                    client().input.selected_char = client().world.map[m].ch_nr;
                }
            } else if (state == MS_RB_UP) {
                client().input.xmove = 0;
                client().commands.look(client().world.map[m].ch_nr);
                client().screen.noshop = 0;
            }
            client().screen.tile_type = 2;
        } else if (state == MS_LB_UP) {
            client().input.selected_char = 0;
        }
    }
}

int mouse_shop(int x, int y, int mode)
{
    int nr;
    int tx, ty;

    if (!client().world.show_shop) {
        return 0;
    }

    x -= client().layout.panels[UI_SHOP].x;
    y -= client().layout.panels[UI_SHOP].y;

    if (x > 279 && x < 296 && y > 0 && y < 14) {
        if (mode == MS_LB_UP) {
            client().world.show_shop = 0;
            client().screen.noshop = QSIZE * 36;
        }
        return 1;
    }

    if (x > 0 && x < 280 && y > 1 && y < 292) {
        tx = x / 35;
        ty = (y - 1) / 35;

        nr = tx + ty * 8;
        if (mode == MS_LB_UP) {
            client().commands.shop(client().world.shop.nr, nr);
        }
        if (mode == MS_RB_UP) {
            client().commands.shop(client().world.shop.nr, nr + MAXSHOP);
        }

        if (client().world.shop.item[nr]) {
            client().input.cursor_type = CT_TAKE;
        } else if (client().world.pl.citem) {
            client().input.cursor_type = CT_DROP;
        }
        client().input.hightlight = HL_SHOP;
        client().input.hightlight_sub = nr;
        return 1;
    }
    return 0;
}

void mouse(int x, int y, int state)
{
    if (!app().init_done) {
        return;
    }

    client().input.hightlight = 0;
    client().input.cursor_type = CT_NONE;

    client().input.mouse_x = x;
    client().input.mouse_y = y;
    if (const Panel *modal = modal_panel()) { /* an open window takes the mouse until closed */
        modal->mouse(x, y, state);
        return;
    }
    if (purse_panel.mouse(x, y, state)) {
        ;
    } else if (autowalk_mouse(x, y, state)) {
        ;
    } else if (log_scroll_mouse(x, y, state)) {
        ;
    } else if (mouse_inventory(x, y, state)) {
        ;
    } else if (mouse_shop(x, y, state)) {
        ;
    } else if (mouse_buttonbox(x, y, state)) {
        ;
    } else if (mouse_statbox(x, y, state)) {
        ;
    } else if (mouse_statbox2(x, y, state)) {
        ;
    } else if (!ui_over_panel(x, y)) {
        mouse_mapbox(x, y, state);
    }
}
