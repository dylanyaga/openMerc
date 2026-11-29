/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

 **************************************************************************/

#include <stdio.h>

#include "core/server.h"
#include "game/depot.h"
#include "game/global_tick.h"
#include "app/game_log.h"

#define MD_HOUR 3600
#define MD_DAY  (MD_HOUR * 24)
#define MD_YEAR 300

void GlobalTick::pay_rent(void)
{
    int cn;

    for (cn = 1; cn < MAXCHARS; cn++) {
        if (world.chars[cn].used == USE_EMPTY) {
            continue;
        }
        if (!(world.chars[cn].flags & (CF_PLAYER))) {
            continue;
        }

        Depot(Character(cn)).pay_rent();
    }
}

void GlobalTick::daily_rules(void)
{
    int cn;

    for (cn = 1; cn < MAXCHARS; cn++) {
        if (world.chars[cn].used == USE_EMPTY) {
            continue;
        }
        if (!(world.chars[cn].flags & (CF_PLAYER))) {
            continue;
        }

        if (Character(cn).count_uniques() > 1) {
            if (world.chars[cn].used == USE_ACTIVE) {
                world.chars[cn].luck -= 5;
                chlog(cn, "reduced luck by 5 to %d for having more than one unique", world.chars[cn].luck);
            }
        } else {
            if (world.chars[cn].luck < 0) {
                world.chars[cn].luck++;
            }
            if (world.chars[cn].luck < 0) {
                world.chars[cn].luck++;
            }
        }
        world.chars[cn].flags &= ~(CF_SHUTUP | CF_NODESC | CF_KICKED);
    }
}

void GlobalTick::tick(void)
{
    int tmp;

    world.globals->mdtime++;
    if (world.globals->mdtime >= MD_DAY) {
        world.globals->mdday++;
        world.globals->mdtime = 0;
        xlog("day %d of the year %d begins", world.globals->mdday, world.globals->mdyear);
        pay_rent();
        daily_rules();
    }

    if (world.globals->mdday >= MD_YEAR) {
        world.globals->mdyear++;
        world.globals->mdday = 1;
    }

    if (world.globals->mdtime < MD_HOUR * 6) {
        world.globals->dlight = 0;
    } else if (world.globals->mdtime < MD_HOUR * 7) {
        world.globals->dlight = (world.globals->mdtime - MD_HOUR * 6) * 255 / MD_HOUR;
    } else if (world.globals->mdtime < MD_HOUR * 22) {
        world.globals->dlight = 255;
    } else if (world.globals->mdtime < MD_HOUR * 23) {
        world.globals->dlight = (MD_HOUR * 23 - world.globals->mdtime) * 255 / MD_HOUR;
    } else {
        world.globals->dlight = 0;
    }

    tmp = world.globals->mdday % 28 + 1;

    world.globals->newmoon = 0;
    world.globals->fullmoon = 0;

    if (tmp == 1) {
        world.globals->newmoon = 1;
        return;
    }
    if (tmp == 15) {
        world.globals->fullmoon = 1;
    }

    if (tmp > 14) {
        tmp = 28 - tmp;
    }
    if (tmp > world.globals->dlight) {
        world.globals->dlight = tmp;
    }
}
