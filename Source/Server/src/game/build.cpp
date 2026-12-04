/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

 **************************************************************************/

#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <stdlib.h>

#include "core/server.h"
#include "app/game.h"
#include "app/game_log.h"

int Builder::place(int nr, int x, int y)
{
    int in, n, m;

    if (x < 0 || x >= MAPX || y < 0 || y >= MAPY) {
        return 0;
    }

    if (Tile(x + y * MAPX)->it) {
        return 0;
    }

    xlog("build: add item %d at %d,%d", nr, x, y);

    if (Tile(x + y * MAPX)->fsprite) {
        Tile(x + y * MAPX)->fsprite = 0;
    }

    if (ItemTemplate(nr)->flags & (IF_TAKE | IF_LOOK | IF_LOOKSPECIAL | IF_USE | IF_USESPECIAL)) {
        in = Item::create(nr).nr();

        if (Item(in)->driver == IDR_PENTAGRAM) {
            for (n = 1, m = 0; n < MAXITEM; n++) {
                if (Item(n)->used == USE_EMPTY) {
                    continue;
                }
                if (Item(n)->driver == IDR_PENTAGRAM) {
                    m = max(Item(n)->data[IDD_PENTA_NUMBER], (unsigned int)m);
                }
            }

            m++;
            game().map.area_log(Character(), Character(), x, y, 1, "Respawn point %d, Level %d.\n", m, level_);
            Item(in)->data[IDD_PENTA_NUMBER] = m;
            Item(in)->data[IDD_PENTA_LEVEL] = level_; // difficulty level
            Item(in)->temp = 0;                       // make sure it isnt reset when doing #reset
        }

        Tile(x + y * MAPX)->it = in;

        Item(in)->x = (short)x;
        Item(in)->y = (short)y;
        Item(in)->carried = 0;
    } else {
        Tile(x + y * MAPX)->fsprite = ItemTemplate(nr)->sprite[0];
        if (ItemTemplate(nr)->flags & IF_MOVEBLOCK) {
            Tile(x + y * MAPX)->flags |= MF_MOVEBLOCK;
        }
        if (ItemTemplate(nr)->flags & IF_SIGHTBLOCK) {
            Tile(x + y * MAPX)->flags |= MF_SIGHTBLOCK;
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
        Tile(x + y * MAPX)->flags ^= in & 0xfffffff;
        return;
    }
    if (in & 0x20000000) {
        nr = in & 0xfffffff;
        if (nr == 1003) // hack for jungle ground
        {
            nr += RANDOM(4);
            if (nr > 1003) {
                nr++;
            }
        }
        if (nr == 542) // hack for street ground
        {
            nr += RANDOM(9);
        }
        if (nr == 551) // hack for grass ground
        {
            nr += RANDOM(4);
        }
        if (nr == 133) // hack for parkett ground
        {
            nr += RANDOM(9);
        }
        if (nr == 142) // hack for parkett ground
        {
            nr += RANDOM(4);
        }
        if (nr == 170) // hack for stone ground
        {
            nr += RANDOM(6);
        }
        if (nr == 704) {
            static const int tab[4] = {704, 659, 660, 688};
            nr = tab[RANDOM(4)];
        }
        if (nr == 950) {
            nr += RANDOM(9);
        }
        if (nr == 959) {
            nr += (x % 3) * 3 + (y % 3);
        }
        if (nr == 16670) {
            nr += RANDOM(4);
        }
        if (nr == 16933) {
            static const int tab[4] = {16933, 16957, 16958, 16959};
            nr = tab[RANDOM(4)];
        }

        Tile(x + y * MAPX)->sprite = nr;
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

    Tile(x + y * MAPX)->fsprite = 0;
    Tile(x + y * MAPX)->flags &= ~(MF_MOVEBLOCK | MF_SIGHTBLOCK);

    nr = Tile(x + y * MAPX)->it;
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
    Tile(x + y * MAPX)->it = 0;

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
    cn->citem = 0;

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
    cn->citem = Character(co)->citem;
    Character(co)->citem = 0;

    /* Destroy item holder */
    game().map.remove(Character(co));
    Character(co)->used = USE_EMPTY;
    cn->data[CHD_COMPANION] = 0;

    cn.update();
}
