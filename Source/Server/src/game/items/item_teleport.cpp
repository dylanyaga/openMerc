/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

 **************************************************************************/

/* Teleports, the labyrinth, ladders, the Seyan'Du portal and explorer points. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core/server.h"
#include "game/items/items.h"
#include "core/funcs.h"

void finish_laby_teleport(int cn, int nr, int exp)
{
    int n, in2;

    if (world.chars[cn].data[CHD_GORGE] < nr) {
        world.chars[cn].data[CHD_GORGE] = nr;
        Character(cn).log(0, "You have solved the %d%s%s%s%s part of the Labyrinth.\n", nr, nr == 1 ? "st" : "",
                          nr == 2 ? "nd" : "", nr == 3 ? "rd" : "", nr >= 4 ? "th" : "");

        Character(cn).give_exp(exp, 0, -1);
        chlog(cn, "Solved Labyrinth Part %d", nr);
    }
    if ((in2 = world.chars[cn].citem) && !(in2 & 0x80000000) && (world.items[in2].flags & IF_LABYDESTROY)) {
        world.chars[cn].citem = 0;
        world.items[in2].used = USE_EMPTY;
        Character(cn).log(1, "Your %s vanished.\n", world.items[in2].reference);
    }
    for (n = 0; n < 40; n++) {
        if ((in2 = world.chars[cn].item[n]) && (world.items[in2].flags & IF_LABYDESTROY)) {
            world.chars[cn].item[n] = 0;
            world.items[in2].used = USE_EMPTY;
            Character(cn).log(1, "Your %s vanished.\n", world.items[in2].reference);
        }
    }
    for (n = 0; n < 20; n++) {
        if ((in2 = world.chars[cn].worn[n]) && (world.items[in2].flags & IF_LABYDESTROY)) {
            world.chars[cn].worn[n] = 0;
            world.items[in2].used = USE_EMPTY;
            Character(cn).log(1, "Your %s vanished.\n", world.items[in2].reference);
        }
    }

    for (n = 0; n < 20; n++) {
        if ((in2 = world.chars[cn].spell[n])) {
            world.chars[cn].spell[n] = 0;
            world.items[in2].used = USE_EMPTY;
            Character(cn).log(1, "Your %s vanished.\n", world.items[in2].name);
        }
    }

    fx_add_effect(FX_GOODMAGIC, 0, world.chars[cn].x, world.chars[cn].y, 0);
    Character(cn).transfer_to(512, 512);
    fx_add_effect(FX_GOODMAGIC, 0, world.chars[cn].x, world.chars[cn].y, 0);

    world.chars[cn].temple_x = world.chars[cn].tavern_x = world.chars[cn].x;
    world.chars[cn].temple_y = world.chars[cn].tavern_y = world.chars[cn].y;
}

static int is_nolab_item(int in)
{
    if (!IS_SANEITEM(in)) {
        return 0;
    }

    switch (world.items[in].temp) {
    case IT_TAVERNSCROLL:   // tavern scroll
    case IT_LAGSCROLL:      // lag scroll
    case IT_GORNSCROLL:     // gorn scroll
    case IT_FORESTSCROLL:   // forest scroll
    case IT_STAFFERSSCROLL: // staffers corner scroll
    case IT_INNSCROLL:      // inn scroll
    case IT_ARENASCROLL:    // arena scroll
        return 1;
    default:
        return 0;
    }
}

int TeleportKind::use(Character c, Item it) const
{
    int cn = c.nr();
    int in = it.nr();
    int n, in2;

    if (!cn) {
        return 1;
    }
    if (world.items[in].flags & IF_USEACTIVATE && !(world.items[in].active)) {
        return 1;
    }

    if ((in2 = world.chars[cn].citem) && is_nolab_item(in2)) {
        world.chars[cn].citem = 0;
        world.items[in2].used = USE_EMPTY;
        Character(cn).log(1, "Your %s vanished.\n", world.items[in2].reference);
    }

    for (n = 0; n < 40; n++) {
        if ((in2 = world.chars[cn].item[n]) && is_nolab_item(in2)) {
            world.chars[cn].item[n] = 0;
            world.items[in2].used = USE_EMPTY;
            Character(cn).log(1, "Your %s vanished.\n", world.items[in2].reference);
        }
    }

    for (n = 0; n < 20; n++) {
        if ((in2 = world.chars[cn].spell[n]) && (world.items[in2].temp == SK_RECALL)) {
            world.chars[cn].spell[n] = 0;
            world.items[in2].used = USE_EMPTY;
        }
    }

    if (world.items[in].data[IDD_TELE_LAB]) // lab-solved teleport
    {
        return use_labtransfer(cn, world.items[in].data[IDD_TELE_LAB], world.items[in].data[IDD_TELE_LABEXP]);
    } else {
        fx_add_effect(FX_GOODMAGIC, 0, world.chars[cn].x, world.chars[cn].y, 0);
        Character(cn).transfer_to(world.items[in].data[IDD_TELE_X], world.items[in].data[IDD_TELE_Y]);
        fx_add_effect(FX_GOODMAGIC, 0, world.chars[cn].x, world.chars[cn].y, 0);
    }

    return 1;
}

int TeleportScrollKind::use(Character c, Item it) const
{
    int cn = c.nr();
    int in2 = it.nr();
    int in;

    if (!cn) {
        return 1;
    }

    chlog(cn, "Used teleport scroll to %d,%d (%s)", world.items[in2].data[IDD_TSCROLL_X],
          world.items[in2].data[IDD_TSCROLL_Y],
          get_area_m(world.items[in2].data[IDD_TSCROLL_X], world.items[in2].data[IDD_TSCROLL_Y], 0));

    if (world.items[in2].data[IDD_TSCROLL_LAGTIME] &&
        world.items[in2].data[IDD_TSCROLL_LAGTIME] + TICKS * 60 * 4 < (unsigned int)world.globals->ticker) {
        chlog(cn, "Lag Scroll Time Difference: %d ticks (%.2fs)",
              world.globals->ticker - world.items[in2].data[IDD_TSCROLL_LAGTIME],
              (world.globals->ticker - world.items[in2].data[IDD_TSCROLL_LAGTIME]) / (double)TICKS);

        Character(cn).log(
                0,
                "Sorry, this lag scroll was too old. You need to use it four minutes after lagging out or earlier!\n");

        return 1;
    }

    in = Item::create(IT_BLANK).nr();
    if (!in) {
        xlog("god_create_item failed in teleport2");
        return 0;
    }

    strcpy(world.items[in].name, "Teleport");
    world.items[in].flags |= IF_SPELL;
    world.items[in].sprite[1] = 90;
    world.items[in].duration = world.items[in].active = 180;
    world.items[in].temp = SK_RECALL;
    world.items[in].power = world.items[in2].power;
    world.items[in].data[IDD_RECALL_X] = world.items[in2].data[IDD_TSCROLL_X];
    world.items[in].data[IDD_RECALL_Y] = world.items[in2].data[IDD_TSCROLL_Y];

    if (!add_spell(cn, in)) {
        Character(cn).log(1, "Magical interference neutralised the %s's effect.\n", world.items[in].name);
        return 0;
    }
    fx_add_effect(FX_CASTERMAGIC, 0, world.chars[cn].x, world.chars[cn].y, 0);

    return 1;
}

int LabyrinthKind::use(Character c, Item it) const
{
    int cn = c.nr();
    int n, in2, flag = 0;

    if ((in2 = world.chars[cn].citem) && is_nolab_item(in2)) {
        world.chars[cn].citem = 0;
        world.items[in2].used = USE_EMPTY;
        Character(cn).log(1, "Your %s vanished.\n", world.items[in2].reference);
    }

    for (n = 0; n < 40; n++) {
        if ((in2 = world.chars[cn].item[n]) && is_nolab_item(in2)) {
            world.chars[cn].item[n] = 0;
            world.items[in2].used = USE_EMPTY;
            Character(cn).log(1, "Your %s vanished.\n", world.items[in2].reference);
        }
    }

    for (n = 0; n < 20; n++) {
        if ((in2 = world.chars[cn].spell[n]) && (world.items[in2].temp == SK_RECALL)) {
            world.chars[cn].spell[n] = 0;
            world.items[in2].used = USE_EMPTY;
        }
    }

    switch (world.chars[cn].data[CHD_GORGE]) {
    case 0:
        fx_add_effect(FX_GOODMAGIC, 0, world.chars[cn].x, world.chars[cn].y, 0);
        flag = Character(cn).transfer_to(64, 56);
        fx_add_effect(FX_GOODMAGIC, 0, world.chars[cn].x, world.chars[cn].y, 0);
        break;
    case 1:
        fx_add_effect(FX_GOODMAGIC, 0, world.chars[cn].x, world.chars[cn].y, 0);
        flag = Character(cn).transfer_to(95, 207);
        fx_add_effect(FX_GOODMAGIC, 0, world.chars[cn].x, world.chars[cn].y, 0);
        break;
    case 2:
        fx_add_effect(FX_GOODMAGIC, 0, world.chars[cn].x, world.chars[cn].y, 0);
        flag = Character(cn).transfer_to(74, 240);
        fx_add_effect(FX_GOODMAGIC, 0, world.chars[cn].x, world.chars[cn].y, 0);
        break;
    case 3:
        fx_add_effect(FX_GOODMAGIC, 0, world.chars[cn].x, world.chars[cn].y, 0);
        flag = Character(cn).transfer_to(37, 370);
        fx_add_effect(FX_GOODMAGIC, 0, world.chars[cn].x, world.chars[cn].y, 0);
        break;
    case 4:
        fx_add_effect(FX_GOODMAGIC, 0, world.chars[cn].x, world.chars[cn].y, 0);
        flag = Character(cn).transfer_to(114, 390);
        fx_add_effect(FX_GOODMAGIC, 0, world.chars[cn].x, world.chars[cn].y, 0);
        break;
    case 5:
        fx_add_effect(FX_GOODMAGIC, 0, world.chars[cn].x, world.chars[cn].y, 0);
        flag = Character(cn).transfer_to(28, 493);
        fx_add_effect(FX_GOODMAGIC, 0, world.chars[cn].x, world.chars[cn].y, 0);
        break;
    case 6:
        fx_add_effect(FX_GOODMAGIC, 0, world.chars[cn].x, world.chars[cn].y, 0);
        flag = Character(cn).transfer_to(24, 534);
        fx_add_effect(FX_GOODMAGIC, 0, world.chars[cn].x, world.chars[cn].y, 0);
        break;
    case 7:
        fx_add_effect(FX_GOODMAGIC, 0, world.chars[cn].x, world.chars[cn].y, 0);
        flag = Character(cn).transfer_to(118, 667);
        fx_add_effect(FX_GOODMAGIC, 0, world.chars[cn].x, world.chars[cn].y, 0);
        break;
    case 8:
        fx_add_effect(FX_GOODMAGIC, 0, world.chars[cn].x, world.chars[cn].y, 0);
        flag = Character(cn).transfer_to(63, 720);
        fx_add_effect(FX_GOODMAGIC, 0, world.chars[cn].x, world.chars[cn].y, 0);
        break;
    case 9:
        fx_add_effect(FX_GOODMAGIC, 0, world.chars[cn].x, world.chars[cn].y, 0);
        flag = Character(cn).transfer_to(53, 838);
        fx_add_effect(FX_GOODMAGIC, 0, world.chars[cn].x, world.chars[cn].y, 0);
        break;
    case 10:
        fx_add_effect(FX_GOODMAGIC, 0, world.chars[cn].x, world.chars[cn].y, 0);
        flag = Character(cn).transfer_to(33, 597);
        fx_add_effect(FX_GOODMAGIC, 0, world.chars[cn].x, world.chars[cn].y, 0);
        break;
    default:
        Character(cn).log(0, "You have already solved all existing parts of the labyrinth. Please come back later.\n");
        break;
    }

    if (flag) {
        world.chars[cn].temple_x = world.chars[cn].tavern_x = world.chars[cn].x;
        world.chars[cn].temple_y = world.chars[cn].tavern_y = world.chars[cn].y;
    }

    return 1;
}

int LadderKind::use(Character c, Item it) const
{
    int cn = c.nr();
    int in = it.nr();
    Character(cn).transfer_to(world.items[in].x + world.items[in].data[IDD_LADDER_DX],
                              world.items[in].y + world.items[in].data[IDD_LADDER_DY]);

    return 1;
}

int MagicPortalKind::use(Character c, Item it) const // out of labyrinth
{
    int cn = c.nr();
    int in = it.nr();
    int n, in2;

    if (!cn) {
        return 1;
    }
    if (world.items[in].flags & IF_USEACTIVATE && !(world.items[in].active)) {
        return 1;
    }

    if ((in2 = world.chars[cn].citem) && is_nolab_item(in2)) {
        world.chars[cn].citem = 0;
        world.items[in2].used = USE_EMPTY;
        Character(cn).log(1, "Your %s vanished.\n", world.items[in2].reference);
    }

    for (n = 0; n < 40; n++) {
        if ((in2 = world.chars[cn].item[n]) && is_nolab_item(in2)) {
            world.chars[cn].item[n] = 0;
            world.items[in2].used = USE_EMPTY;
            Character(cn).log(1, "Your %s vanished.\n", world.items[in2].reference);
        }
    }

    for (n = 0; n < 20; n++) {
        if ((in2 = world.chars[cn].spell[n]) && (world.items[in2].temp == SK_RECALL)) {
            world.chars[cn].spell[n] = 0;
            world.items[in2].used = USE_EMPTY;
        }
    }

    fx_add_effect(FX_GOODMAGIC, 0, world.chars[cn].x, world.chars[cn].y, 0);
    Character(cn).transfer_to(world.items[in].data[IDD_TELE_X], world.items[in].data[IDD_TELE_Y]);
    fx_add_effect(FX_GOODMAGIC, 0, world.chars[cn].x, world.chars[cn].y, 0);

    if ((in2 = world.chars[cn].citem) && !(in2 & 0x80000000) && (world.items[in2].flags & IF_LABYDESTROY)) {
        world.chars[cn].citem = 0;
        world.items[in2].used = USE_EMPTY;
        Character(cn).log(1, "Your %s vanished.\n", world.items[in2].reference);
    }
    for (n = 0; n < 40; n++) {
        if ((in2 = world.chars[cn].item[n]) && (world.items[in2].flags & IF_LABYDESTROY)) {
            world.chars[cn].item[n] = 0;
            world.items[in2].used = USE_EMPTY;
            Character(cn).log(1, "Your %s vanished.\n", world.items[in2].reference);
        }
    }
    for (n = 0; n < 20; n++) {
        if ((in2 = world.chars[cn].worn[n]) && (world.items[in2].flags & IF_LABYDESTROY)) {
            world.chars[cn].worn[n] = 0;
            world.items[in2].used = USE_EMPTY;
            Character(cn).log(1, "Your %s vanished.\n", world.items[in2].reference);
        }
    }

    if (world.chars[cn].kindred & KIN_PURPLE) {
        world.chars[cn].temple_x = world.chars[cn].tavern_x = 558;
        world.chars[cn].temple_y = world.chars[cn].tavern_y = 542;
    } else if (world.chars[cn].flags & CF_STAFF) {
        world.chars[cn].temple_x = world.chars[cn].tavern_x = 813;
        world.chars[cn].temple_y = world.chars[cn].tavern_y = 165;
    } else {
        world.chars[cn].temple_x = world.chars[cn].tavern_x = 512;
        world.chars[cn].temple_y = world.chars[cn].tavern_y = 512;
    }

    return 1;
}

int SeyanPortalKind::use(Character c, Item it) const
{
    int cn = c.nr();
    int in = it.nr();
    int in2, n;

    if (!cn) {
        return 0;
    }

    if (world.chars[cn].kindred & KIN_SEYAN_DU) {
        Character(cn).log(0, "You're already Seyan'Du, aren't you?\n");
    } else {
        Character(cn).log(0, "The Seyan'Du welcome you among their ranks, %s!\n", world.chars[cn].name);
        if (world.chars[cn].kindred & KIN_MALE) {
            god_racechange(cn, CT_SEYANDU_M);
        } else {
            god_racechange(cn, CT_SEYANDU_F);
        }

        in2 = Item::create(IT_SEYANSWORD).nr();
        Character(cn).take(Item(in2));
        world.items[in2].data[IDD_SEYANSWORD_OWNER] = cn;
    }

    if ((in2 = world.chars[cn].citem) && !(in2 & 0x80000000) && (world.items[in2].flags & IF_LABYDESTROY)) {
        world.chars[cn].citem = 0;
        world.items[in2].used = USE_EMPTY;
        Character(cn).log(1, "Your %s vanished.\n", world.items[in2].reference);
    }
    for (n = 0; n < 40; n++) {
        if ((in2 = world.chars[cn].item[n]) && (world.items[in2].flags & IF_LABYDESTROY)) {
            world.chars[cn].item[n] = 0;
            world.items[in2].used = USE_EMPTY;
            Character(cn).log(1, "Your %s vanished.\n", world.items[in2].reference);
        }
    }
    for (n = 0; n < 20; n++) {
        if ((in2 = world.chars[cn].worn[n]) && (world.items[in2].flags & IF_LABYDESTROY)) {
            world.chars[cn].worn[n] = 0;
            world.items[in2].used = USE_EMPTY;
            Character(cn).log(1, "Your %s vanished.\n", world.items[in2].reference);
        }
    }

    fx_add_effect(FX_GOODMAGIC, 0, world.chars[cn].x, world.chars[cn].y, 0);
    Character(cn).transfer_to(world.items[in].data[IDD_TELE_X], world.items[in].data[IDD_TELE_Y]);
    fx_add_effect(FX_GOODMAGIC, 0, world.chars[cn].x, world.chars[cn].y, 0);

    return 1;
}

int ExplorerPointKind::use(Character c, Item it) const
{
    int cn = c.nr();
    int in = it.nr();
    int exp;

    if (!(world.chars[cn].data[CHD_EXPLORE1ST + 0] & world.items[in].data[IDD_EXPLORE_FLAGS1ST]) &&
        !(world.chars[cn].data[CHD_EXPLORE1ST + 1] & world.items[in].data[IDD_EXPLORE_FLAGS1ST + 1]) &&
        !(world.chars[cn].data[CHD_EXPLORE1ST + 2] & world.items[in].data[IDD_EXPLORE_FLAGS1ST + 2]) &&
        !(world.chars[cn].data[CHD_EXPLORE1ST + 3] & world.items[in].data[IDD_EXPLORE_FLAGS1ST + 3])) {
        world.chars[cn].data[CHD_EXPLORE1ST + 0] |= world.items[in].data[IDD_EXPLORE_FLAGS1ST];
        world.chars[cn].data[CHD_EXPLORE1ST + 1] |= world.items[in].data[IDD_EXPLORE_FLAGS1ST + 1];
        world.chars[cn].data[CHD_EXPLORE1ST + 2] |= world.items[in].data[IDD_EXPLORE_FLAGS1ST + 2];
        world.chars[cn].data[CHD_EXPLORE1ST + 3] |= world.items[in].data[IDD_EXPLORE_FLAGS1ST + 3];

        Character(cn).log(0, "You found a new exploration point!\n");
        world.chars[cn].luck += 10;

        exp = world.items[in].data[IDD_EXPLORE_EXP] / 2 +
              RANDOM(world.items[in].data[IDD_EXPLORE_EXP]); // some randomness
        exp = min(world.chars[cn].points_tot / 10, exp);     // not more than 10% of total experience
        exp += RANDOM(exp / 10 + 1); // some more randomness (needs +1 to avoid division by zero)

        xlog("exp point giving %d (%d) exp, char has %d exp", exp, world.items[in].data[IDD_EXPLORE_EXP],
             world.chars[cn].points_tot);
        Character(cn).give_exp(exp, 0, -1);

    } else {
        Character(cn).log(1, "Hmm. Seems somewhat familiar. You've been here before...\n");
    }

    return 1;
}
