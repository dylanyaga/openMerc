/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

 **************************************************************************/

/* The pentagram quest (enemy spawns, solving, the pentagram tick) and the blood pentagram. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core/server.h"
#include "game/items/items.h"
#include "core/funcs.h"
#include "app/game.h"

static void boost_char(int cn, int divi)
{
    int n, in, rank, exp;
    char buf[80];

    for (n = 0; n < 5; n++) {
        if (world.chars[cn].attrib[n][0] > divi) {
            world.chars[cn].attrib[n][0] += RANDOM(world.chars[cn].attrib[n][0] / divi);
        }
    }
    for (n = 0; n < MAXSKILL; n++) {
        if (world.chars[cn].skill[n][0] > divi) {
            world.chars[cn].skill[n][0] += RANDOM(world.chars[cn].skill[n][0] / divi);
        }
    }

    // name and reference = "Strong <name>", cut to 39 characters, the rest of
    // the 40 bytes zeroed (what strncpy(dst, buf, 39) + dst[39] = 0 did,
    // written so the compiler doesn't warn about the deliberate cut)
    sprintf(buf, "Strong %s", world.chars[cn].name);
    memset(world.chars[cn].name, 0, 40);
    memcpy(world.chars[cn].name, buf, min(strlen(buf), (size_t)39));
    memset(world.chars[cn].reference, 0, 40);
    memcpy(world.chars[cn].reference, buf, min(strlen(buf), (size_t)39));

    in = Item::create(IT_SOULSTONE).nr();
    if (in) {
        exp = world.chars[cn].points_tot / 10 + RANDOM(world.chars[cn].points_tot / 20 + 1);
        rank = Ranks::rank_of(exp);

        sprintf(world.items[in].name, "Soulstone");
        sprintf(world.items[in].reference, "soulstone");
        sprintf(world.items[in].description, "Level %d soulstone, holding %d exp.", rank, exp);

        world.items[in].data[IDD_SOUL_RANK] = rank;
        world.items[in].data[IDD_SOUL_EXP] = exp;
        world.items[in].temp = 0;
        world.items[in].driver = IDR_SOULSTONE;

        Character(cn).take(Item(in));
    }
}

static int spawn_penta_enemy(int in)
{
    int cn, tmp;

    if (world.items[in].data[IDD_PENTA_LEVEL] == 10) {
        tmp = RANDOM(2) + 9;
    } else if (world.items[in].data[IDD_PENTA_LEVEL] == 11) {
        tmp = RANDOM(2) + 11;
    } else if (world.items[in].data[IDD_PENTA_LEVEL] == 17) {
        tmp = RANDOM(2) + 17;
    } else if (world.items[in].data[IDD_PENTA_LEVEL] == 18) {
        tmp = RANDOM(2) + 18;
    } else if (world.items[in].data[IDD_PENTA_LEVEL] == 21) {
        tmp = 22;
    } else if (world.items[in].data[IDD_PENTA_LEVEL] == 22) {
        tmp = 23;
    } else if (world.items[in].data[IDD_PENTA_LEVEL] == 23) {
        tmp = 24;
    } else {
        tmp = RANDOM(3) - 1 + world.items[in].data[IDD_PENTA_LEVEL];
    }

    if (tmp < 0) {
        tmp = 0;
    }

    if (tmp >= 22) {
        tmp -= 22;
        if (tmp > 3) {
            tmp = 3;
        }
        cn = Npc::spawn(CT_PENTATOP1ST + tmp, 0).nr();
    } else if (tmp > 17) {
        tmp -= 17;
        if (tmp > 4) {
            tmp = 4;
        }
        cn = Npc::spawn(CT_PENTAICE1ST + tmp, 0).nr();
    } else {
        cn = Npc::spawn(CT_PENTA1ST + tmp, 0).nr();
    }

    if (!cn) {
        return 0;
    }
    world.chars[cn].flags &= ~CF_RESPAWN;
    world.chars[cn].data[0] = in;
    world.chars[cn].data[NPD_RESTPOS] = world.items[in].x + world.items[in].y * MAPX;
    world.chars[cn].data[NPD_RANDWALK] = TICKS * 60 * 2;
    world.chars[cn].data[NPD_RANDWALKDIST] = 8;
    world.chars[cn].dir = 1;

    if (!RANDOM(25)) {
        boost_char(cn, 5);
    }

    if (!Character(cn).place_near(world.items[in].x, world.items[in].y)) {
        Character(cn).destroy_items();
        world.chars[cn].used = USE_EMPTY;
        return 0;
    } else {
        return cn;
    }
}

void PentagramQuest::new_round(int players_online)
{
    needed_ = players_online + RANDOM(20) + RANDOM(20) + RANDOM(20);
    xlog("New solve will be at %d (%d online)", needed_, players_online);
}

static void solved_pentagram(int cn, int in)
{
    int n, bonus;

    bonus = (world.items[in].data[IDD_PENTA_NUMBER] * world.items[in].data[IDD_PENTA_NUMBER] * 3) / 7 + 1;
    world.chars[cn].data[CHD_PENTEXP] += bonus;

    Character(cn).log(0, "You solved the pentagram quest. Congratulations! You will get %d bonus experience points.\n",
                      bonus);
    chlog(cn, "Solved pentagram quest");

    for (n = 1; n < MAXCHARS; n++) {
        if (world.chars[n].used == USE_EMPTY) {
            continue;
        }
        if (!(world.chars[n].flags & (CF_PLAYER | CF_USURP))) {
            continue;
        }

        if (world.chars[n].used == USE_ACTIVE) {
            if (n != cn) {
                Character(n).log(0, "%s solved the pentagram quest!\n", world.chars[cn].name);
            }
        }

        if (world.chars[n].data[CHD_PENTEXP]) {
            Character(n).give_exp(world.chars[n].data[CHD_PENTEXP], 0, -1);
            world.chars[n].data[CHD_PENTEXP] = 0;
        }
    }

    for (n = 1; n < MAXITEM; n++) {
        if (world.items[n].used == USE_EMPTY) {
            continue;
        }
        if (world.items[n].driver != IDR_PENTAGRAM) {
            continue;
        }
        if (world.items[n].active == 0) {
            if (world.items[n].light[0] != world.items[n].light[1] && world.items[n].x > 0) {
                game().map.add_light(world.items[n].x, world.items[n].y,
                                     world.items[n].light[1] - world.items[n].light[0]);
            }
        }
        world.items[n].duration = world.items[n].active = TICKS * (10 + RANDOM(20));
    }
    game().pentagrams.new_round(world.globals->players_online);
}

int PentagramKind::use(Character c, Item it) const
{
    int cn = c.nr();
    int in = it.nr();
    int n, v, tot = 0, act = 0, b[5] = {0, 0, 0, 0, 0}, bv[5] = {0, 0, 0, 0, 0}, exp = 0, co, m;
    int r1, r2;

    if (world.items[in].active) {
        if (cn) {
            Character(cn).log(0, "This pentagram is already active.\n");
        } else {
            for (m = 1; m < 4; m++) {
                if ((co = world.items[in].data[m]) == 0 || world.chars[co].data[0] != in ||
                    world.chars[co].used == USE_EMPTY || (world.chars[co].flags & CF_BODY)) {
                    world.items[in].data[m] = spawn_penta_enemy(in);
                }
            }
        }
        return 0;
    }

    r1 = Character(cn).rank();
    r2 = world.items[in].data[IDD_PENTA_LEVEL];
    if (r2 < 5) {
        r2 += 5;
    } else if (r2 < 7) {
        r2 += 6;
    } else if (r2 < 9) {
        r2 += 7;
    } else if (r2 < 11) {
        r2 += 8;
    } else {
        r2 += 9;
    }

    if (r1 > r2) {
        Character(cn).log(0, "You cannot use this pentagram. It is reserved for rank %s and below.\n",
                          rank_name[min(23, max(0, r2))]);
        return 0;
    }

    v = world.items[in].data[IDD_PENTA_NUMBER];
    world.items[in].data[IDD_PENTA_ACTIVATOR] = cn;
    world.items[in].duration = -1;

    Character(cn).log(1, "You activated the pentagram with the value %d. It is worth %d experience point%s.\n", v,
                      (v * v) / 7 + 1, v == 1 ? "" : "s");

    for (n = 1; n < MAXITEM; n++) {
        if (world.items[n].used == USE_EMPTY) {
            continue;
        }
        if (world.items[n].driver != IDR_PENTAGRAM) {
            continue;
        }
        tot++;
        if (n != in && world.items[n].active != (unsigned int)-1) {
            continue;
        }
        act++;
        if (world.items[n].data[IDD_PENTA_ACTIVATOR] != (unsigned int)cn) {
            continue;
        }

        v = world.items[n].data[IDD_PENTA_NUMBER];
        if (v > bv[0]) {
            bv[4] = bv[3];
            bv[3] = bv[2];
            bv[2] = bv[1];
            bv[1] = bv[0];
            bv[0] = v;
            b[4] = b[3];
            b[3] = b[2];
            b[2] = b[1];
            b[1] = b[0];
            b[0] = n;
        } else if (v > bv[1]) {
            bv[4] = bv[3];
            bv[3] = bv[2];
            bv[2] = bv[1];
            bv[1] = v;
            b[4] = b[3];
            b[3] = b[2];
            b[2] = b[1];
            b[1] = n;
        } else if (v > bv[2]) {
            bv[4] = bv[3];
            bv[3] = bv[2];
            bv[2] = v;
            b[4] = b[3];
            b[3] = b[2];
            b[2] = n;
        } else if (v > bv[3]) {
            bv[4] = bv[3];
            bv[3] = v;
            b[4] = b[3];
            b[3] = n;
        } else if (v > bv[4]) {
            bv[4] = v;
            b[4] = n;
        }
    }

    if (b[0]) {
        Character(cn).log(1, "You're holding:\n");
    }

    for (n = 0; n < 5; n++) {
        if (b[n]) {
            Character(cn).log(1, "Pentagram %3d, worth %5d point%s.\n", bv[n], (bv[n] * bv[n]) / 7 + 1,
                              bv[n] == 1 ? "" : "s");
            exp += (bv[n] * bv[n]) / 7 + 1;
        }
    }
    world.chars[cn].data[CHD_PENTEXP] = exp;
    Character(cn).log(1,
                      "Your pentagrammas are worth a total of %d experience points. Note that only the highest 5 "
                      "pentagrammas count towards your experience bonus.\n",
                      exp);
    Character(cn).log(1, "There are %d pentagrammas total, of which %d are active.\n", tot, act);

    chlog(cn, "Activated pentagram %d (%d of %d)", world.items[in].data[IDD_PENTA_NUMBER], act,
          game().pentagrams.needed());

    if (act >= game().pentagrams.needed()) {
        solved_pentagram(cn, in);
        return 0;
    }

    for (m = 1; m < 4; m++) {
        if ((co = world.items[in].data[m]) == 0 || world.chars[co].data[0] != in || world.chars[co].used == USE_EMPTY ||
            (world.chars[co].flags & CF_BODY)) {
            world.items[in].data[m] = spawn_penta_enemy(in);
        }
    }

    return 1;
}

int BloodPentaKind::use(Character c, Item it) const
{
    int cn = c.nr();
    int in = it.nr();

    if (!cn) {
        return 0;
    }

    Character(cn).log(1, "You try to wipe off the blood, but it seems to be coming back slowly.\n");
    world.items[in].data[IDD_BLOODPENTA_STATE] = 1;
    world.items[in].sprite[0] =
            world.items[in].data[IDD_BLOODPENTA_SPRITE] + world.items[in].data[IDD_BLOODPENTA_STATE];

    return 1;
}

void pentagram(int in)
{
    int n, cn;

    if (world.items[in].active) {
        return;
    }
    if (RANDOM(18)) {
        return;
    }

    for (n = 1; n < 4; n++) {
        if ((cn = world.items[in].data[n]) == 0 || world.chars[cn].data[0] != in || world.chars[cn].used == USE_EMPTY ||
            (world.chars[cn].flags & CF_BODY)) {
            world.items[in].data[n] = spawn_penta_enemy(in);
            break;
        }
    }
}

void BloodPentaKind::expire(Item it) const
{
    int in = it.nr();

    if (world.items[in].data[IDD_BLOODPENTA_STATE]) {
        world.items[in].data[IDD_BLOODPENTA_STATE]++;
        if (world.items[in].data[IDD_BLOODPENTA_STATE] > 7) {
            world.items[in].data[IDD_BLOODPENTA_STATE] = 0;
        }
        world.items[in].sprite[0] =
                world.items[in].data[IDD_BLOODPENTA_SPRITE] + world.items[in].data[IDD_BLOODPENTA_STATE];
    }
}
