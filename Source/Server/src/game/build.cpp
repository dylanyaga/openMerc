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

    if (world.map[x + y * MAPX].it) {
        return 0;
    }

    xlog("build: add item %d at %d,%d", nr, x, y);

    if (world.map[x + y * MAPX].fsprite) {
        world.map[x + y * MAPX].fsprite = 0;
    }

    if (world.item_templates[nr].flags & (IF_TAKE | IF_LOOK | IF_LOOKSPECIAL | IF_USE | IF_USESPECIAL)) {
        in = Item::create(nr).nr();

        if (world.items[in].driver == IDR_PENTAGRAM) {
            for (n = 1, m = 0; n < MAXITEM; n++) {
                if (world.items[n].used == USE_EMPTY) {
                    continue;
                }
                if (world.items[n].driver == IDR_PENTAGRAM) {
                    m = max(world.items[n].data[IDD_PENTA_NUMBER], (unsigned int)m);
                }
            }

            m++;
            game().map.area_log(Character(), Character(), x, y, 1, "Respawn point %d, Level %d.\n", m, level_);
            world.items[in].data[IDD_PENTA_NUMBER] = m;
            world.items[in].data[IDD_PENTA_LEVEL] = level_; // difficulty level
            world.items[in].temp = 0;                       // make sure it isnt reset when doing #reset
        }

        world.map[x + y * MAPX].it = in;

        world.items[in].x = (short)x;
        world.items[in].y = (short)y;
        world.items[in].carried = 0;
    } else {
        world.map[x + y * MAPX].fsprite = world.item_templates[nr].sprite[0];
        if (world.item_templates[nr].flags & IF_MOVEBLOCK) {
            world.map[x + y * MAPX].flags |= MF_MOVEBLOCK;
        }
        if (world.item_templates[nr].flags & IF_SIGHTBLOCK) {
            world.map[x + y * MAPX].flags |= MF_SIGHTBLOCK;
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
        world.map[x + y * MAPX].flags ^= in & 0xfffffff;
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

        world.map[x + y * MAPX].sprite = nr;
        return;
    }

    nr = place(in, x, y);
    if (!nr) {
        return;
    }

    if (world.items[nr].active) {
        if (world.items[nr].light[1]) {
            game().map.add_light(x, y, world.items[nr].light[1]);
        }
    } else {
        if (world.items[nr].light[0]) {
            game().map.add_light(x, y, world.items[nr].light[0]);
        }
    }
}

void Builder::remove(int x, int y)
{
    int nr;

    if (x < 0 || x >= MAPX || y < 0 || y >= MAPY) {
        return;
    }

    world.map[x + y * MAPX].fsprite = 0;
    world.map[x + y * MAPX].flags &= ~(MF_MOVEBLOCK | MF_SIGHTBLOCK);

    nr = world.map[x + y * MAPX].it;
    if (!nr) {
        return;
    }

    if (world.items[nr].active) {
        if (world.items[nr].light[1]) {
            game().map.add_light(x, y, -world.items[nr].light[1]);
        }
    } else {
        if (world.items[nr].light[0]) {
            game().map.add_light(x, y, -world.items[nr].light[0]);
        }
    }

    world.items[nr].used = 0;
    world.map[x + y * MAPX].it = 0;

    xlog("build: remove item from %d,%d", x, y);
}
