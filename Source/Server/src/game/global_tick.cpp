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
        if (Character(cn)->used == USE_EMPTY) {
            continue;
        }
        if (!(Character(cn)->flags & (CF_PLAYER))) {
            continue;
        }

        Depot(Character(cn)).pay_rent();
    }
}

void GlobalTick::daily_rules(void)
{
    int cn;

    for (cn = 1; cn < MAXCHARS; cn++) {
        if (Character(cn)->used == USE_EMPTY) {
            continue;
        }
        if (!(Character(cn)->flags & (CF_PLAYER))) {
            continue;
        }

        if (Character(cn).count_uniques() > 1) {
            if (Character(cn)->used == USE_ACTIVE) {
                Character(cn)->luck -= 5;
                chlog(cn, "reduced luck by 5 to %d for having more than one unique", Character(cn)->luck);
            }
        } else {
            if (Character(cn)->luck < 0) {
                Character(cn)->luck++;
            }
            if (Character(cn)->luck < 0) {
                Character(cn)->luck++;
            }
        }
        Character(cn)->flags &= ~(CF_SHUTUP | CF_NODESC | CF_KICKED);
    }
}

void GlobalTick::tick(void)
{
    int tmp;

    globals()->mdtime++;
    if (globals()->mdtime >= MD_DAY) {
        globals()->mdday++;
        globals()->mdtime = 0;
        xlog("day %d of the year %d begins", globals()->mdday, globals()->mdyear);
        pay_rent();
        daily_rules();
    }

    if (globals()->mdday >= MD_YEAR) {
        globals()->mdyear++;
        globals()->mdday = 1;
    }

    if (globals()->mdtime < MD_HOUR * 6) {
        globals()->dlight = 0;
    } else if (globals()->mdtime < MD_HOUR * 7) {
        globals()->dlight = (globals()->mdtime - MD_HOUR * 6) * 255 / MD_HOUR;
    } else if (globals()->mdtime < MD_HOUR * 22) {
        globals()->dlight = 255;
    } else if (globals()->mdtime < MD_HOUR * 23) {
        globals()->dlight = (MD_HOUR * 23 - globals()->mdtime) * 255 / MD_HOUR;
    } else {
        globals()->dlight = 0;
    }

    tmp = globals()->mdday % 28 + 1;

    globals()->newmoon = 0;
    globals()->fullmoon = 0;

    if (tmp == 1) {
        globals()->newmoon = 1;
        return;
    }
    if (tmp == 15) {
        globals()->fullmoon = 1;
    }

    if (tmp > 14) {
        tmp = 28 - tmp;
    }
    if (tmp > globals()->dlight) {
        globals()->dlight = tmp;
    }
}
