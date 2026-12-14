/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <stdlib.h>

#include "Common/ground.h"
#include "core/server.h"
#include "game/items/item_data.h"
#include "app/game.h"
#include "app/game_log.h"

int Builder::place(int nr, int x, int y)
{
    int in, n, m;

    if (x < 0 || x >= MAPX || y < 0 || y >= MAPY) {
        return 0;
    }

    if (Tile::at(x, y)->it) {
        return 0;
    }

    xlog("build: add item %d at %d,%d", nr, x, y);

    if (Tile::at(x, y)->fsprite) {
        Tile::at(x, y)->fsprite = 0;
    }

    if (ItemTemplate(nr)->flags & (IF_TAKE | IF_LOOK | IF_LOOKSPECIAL | IF_USE | IF_USESPECIAL)) {
        in = Item::create(nr).nr();

        if (Item(in)->driver == IDR_PENTAGRAM) {
            for (n = 1, m = 0; n < MAXITEM; n++) {
                if (Item(n)->used == USE_EMPTY) {
                    continue;
                }
                if (Item(n)->driver == IDR_PENTAGRAM) {
                    m = max(PentagramData(Item(n)).number(), (unsigned int)m);
                }
            }

            m++;
            game().map.area_log(Character(), Character(), x, y, 1, "Respawn point %d, Level %d.\n", m, level_);
            PentagramData(Item(in)).set_number(m);
            PentagramData(Item(in)).set_level(level_); // difficulty level
            Item(in)->temp = 0;                        // make sure it isnt reset when doing #reset
        }

        Tile::at(x, y)->it = in;

        Item(in)->x = (short)x;
        Item(in)->y = (short)y;
        Item(in)->carried = 0;
    } else {
        Tile::at(x, y)->fsprite = ItemTemplate(nr)->sprite[0];
        if (ItemTemplate(nr)->flags & IF_MOVEBLOCK) {
            Tile::at(x, y)->flags |= MF_MOVEBLOCK;
        }
        if (ItemTemplate(nr)->flags & IF_SIGHTBLOCK) {
            Tile::at(x, y)->flags |= MF_SIGHTBLOCK;
        }
        return 0;
    }

    return in;
}

void Builder::drop(int x, int y, int in)
{
    int nr;

    if (x < 0 || x >= MAPX || y < 0 || y >= MAPY) {
        return;
    }

    if (in & 0x40000000) {
        Tile::at(x, y)->flags ^= in & 0xfffffff;
        return;
    }
    if (in & 0x20000000) {
        nr = ground_variant((int)(in & 0xfffffff), x, y, [](int n) { return (int)RANDOM(n); });
        Tile::at(x, y)->sprite = nr;
        return;
    }

    nr = place(in, x, y);
    if (!nr) {
        return;
    }

    if (Item(nr)->active) {
        if (Item(nr)->light[1]) {
            game().map.add_light(x, y, Item(nr)->light[1]);
        }
    } else {
        if (Item(nr)->light[0]) {
            game().map.add_light(x, y, Item(nr)->light[0]);
        }
    }
}

void Builder::remove(int x, int y)
{
    int nr;

    if (x < 0 || x >= MAPX || y < 0 || y >= MAPY) {
        return;
    }

    Tile::at(x, y)->fsprite = 0;
    Tile::at(x, y)->flags &= ~(MF_MOVEBLOCK | MF_SIGHTBLOCK);

    nr = Tile::at(x, y)->it;
    if (!nr) {
        return;
    }

    if (Item(nr)->active) {
        if (Item(nr)->light[1]) {
            game().map.add_light(x, y, -Item(nr)->light[1]);
        }
    } else {
        if (Item(nr)->light[0]) {
            game().map.add_light(x, y, -Item(nr)->light[0]);
        }
    }

    Item(nr)->used = 0;
    Tile::at(x, y)->it = 0;

    xlog("build: remove item from %d,%d", x, y);
}

/* leaving build mode (#build 0, #tavern, a tavern tile, logging out, dying):
   the markers go, the god's own items come back from the holder */
void Character::leave_build_mode() const
{
    Character cn = *this;
    int co, n, in;

    if (!cn.is_building()) {
        return;
    }

    /* Empty builder's inventory */
    for (n = 0; n < MAXINV; n++) {
        cn->item[n] = 0;
    }
    cn.hand().clear();

    /* Reset build mode */
    cn->flags &= ~(CF_BUILDMODE);
    cn->misc_action = DR_IDLE;
    cn.log(3, "Now out of build mode.\n");

    /* Retrieve inventory from item holder */
    co = cn->data[CHD_COMPANION];
    if (!co) {
        cn.log(0, "Could not find your item holder!\n");
        return;
    }

    /* Transfer inventory */
    for (n = 0; n < MAXINV; n++) {
        in = Character(co)->item[n];
        if (in) {
            cn->item[n] = in;
            Character(co)->item[n] = 0;
            Item(in)->carried = cn.nr();
        }
    }
    Character(co).hand().move_to(cn.hand());

    /* Destroy item holder */
    game().map.remove(Character(co));
    Character(co)->used = USE_EMPTY;
    cn->data[CHD_COMPANION] = 0;

    cn.update();
}
