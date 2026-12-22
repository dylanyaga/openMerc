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
#include "game/equipment.h"
#include "game/layout.h"
#include "game/mouse.h"
#include "app/client_root.h"
#include "app/app.h"
#include "platform/sound.h"

bool equip_blocked(const EquipPlace &place)
{
    const cplayer &pl = client().world.pl;

    if (place.worn == WN_LHAND && (pl.worn_p[WN_RHAND] & PL_TWOHAND)) {
        return true;
    }
    return pl.citem && !(pl.citem_p & place.placement);
}

/* the mouse over a slot that holds an item (or none): a click uses the item, with Shift it changes places with what
   the player holds; false with any other key: the click means nothing there */
static bool over_slot(int item, int highlight, int slot)
{
    InputState &in = client().input;
    const bool holding = client().world.pl.citem != 0;
    const int keys = held_keys() & (HELD_SHIFT | HELD_CTRL);

    in.hightlight = highlight;
    in.hightlight_sub = slot;
    if (keys == 0) {
        in.cursor_type = item ? CT_USE : CT_NONE;
    } else if (keys == HELD_SHIFT) {
        in.cursor_type = item ? (holding ? CT_SWAP : CT_TAKE) : (holding ? CT_DROP : CT_NONE);
    } else {
        in.cursor_type = CT_NONE;
        return false;
    }
    return true;
}

int mouse_inventory(int x, int y, int state)
{
    const Layout &l = client().layout;
    const int px = x - l.panels[UI_INV].x, py = y - l.panels[UI_INV].y;

    if (mouse_backpack_arrows(x, y, state)) {
        return 1;
    }
    if (px <= 0 || px >= l.inv_cols * 35 - 1 || py <= 1 || py >= l.inv_rows * 35) {
        return 0;
    }
    const int slot = px / 35 + (py - 1) / 35 * l.inv_cols + (int)client().screen.inv_pos;

    if (over_slot(client().world.pl.item[slot], HL_BACKPACK, slot)) {
        if (state == MS_LB_UP) {
            client().commands.inv(held_keys() & HELD_SHIFT ? InvAction::BackpackSwap : InvAction::BackpackUse, slot,
                                  client().input.selected_char);
        } else if (state == MS_RB_UP) {
            client().commands.inv_look(slot);
        }
    }
    return 1;
}

/* the worn items of the character's window (the layout knows where its places are) */
int mouse_worn(int x, int y, int state)
{
    const int place = ui_equip_place(x, y);

    if (place < 0) {
        return 0;
    }
    const int slot = equip_places[place].worn, co = client().input.selected_char;

    if (over_slot(client().world.pl.worn[slot], HL_EQUIPMENT, slot)) {
        if (state == MS_LB_UP) {
            client().commands.inv(held_keys() & HELD_SHIFT ? InvAction::WornSwap : InvAction::WornUse, slot, co);
        } else if (state == MS_RB_UP) {
            client().commands.inv(InvAction::WornLook, slot, co);
        }
    }
    return 1;
}
