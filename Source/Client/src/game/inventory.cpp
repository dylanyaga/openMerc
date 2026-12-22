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
#include "game/layout.h"
#include "game/mouse.h"
#include "app/client_root.h"
#include "app/app.h"
#include "platform/sound.h"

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

    if (mouse_backpack_arrows(x, y, mode)) {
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

    return 0;
}

/* the worn items of the character's window (the layout knows where its slots are) */
int mouse_worn(int x, int y, int mode)
{
    int tx, ty, keys = 0;

    if (app().platform->key_down(VK_SHIFT)) {
        keys |= 1;
    }
    if (app().platform->key_down(VK_CONTROL)) {
        keys |= 2;
    }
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
