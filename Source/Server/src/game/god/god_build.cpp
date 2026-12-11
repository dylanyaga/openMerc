/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

 **************************************************************************/

/* Build mode (#build) and the palette it puts in the builder's pack. */

#include "core/server.h"
#include "app/game_log.h"
#include "game/god/god.h"

static int god_build_start(Character cn)
{
    int co, n, in;

    if ((co = cn->data[CHD_COMPANION])) {
        cn.log(0, "Get rid of %s first.\n", Character(co)->name);
        return 0;
    }
    /* Create char to hold inventory */
    co = Character::create(1, 0).nr();
    if (!co) {
        cn.log(0, "Could not create item holder for you.\n");
        return 0;
    }
    cn->data[CHD_COMPANION] = co;

    /* Transfer inventory */
    for (n = 0; n < MAXINV; n++) {
        in = cn->item[n];
        if (in) {
            Character(co)->item[n] = in;
            cn->item[n] = 0;
            Item(in)->carried = co;
        }
    }
    cn.hand().move_to(Character(co).hand());

    {
        // was sprintf, which ran past name[40] into reference for names over
        // 30 chars; the same for shorter names, cut to 30 chars otherwise
        char owner[sizeof(cn->name) + 1];

        snprintf(owner, sizeof(owner), "%.*s", (int)sizeof(cn->name), cn->name);
        snprintf(Character(co)->name, sizeof(Character(co)->name), "%.30s's holder", owner);
    }
    Character(co).place_at(10, 10);

    /* Set build mode flag */
    cn->flags |= CF_BUILDMODE;
    cn.update();

    return 1;
}

static void god_build_equip(Character cn, int x)
{
    int n, m;

    m = 0;
    switch (x) {
    case 0:
        cn->item[m++] = 0x40000000 | MF_MOVEBLOCK;
        cn->item[m++] = 0x40000000 | MF_SIGHTBLOCK;
        cn->item[m++] = 0x40000000 | MF_INDOORS;
        cn->item[m++] = 0x40000000 | MF_ARENA;
        cn->item[m++] = 0x40000000 | MF_NOMONST;
        cn->item[m++] = 0x40000000 | MF_BANK;
        cn->item[m++] = 0x40000000 | MF_TAVERN;
        cn->item[m++] = 0x40000000 | MF_NOMAGIC;
        cn->item[m++] = 0x40000000 | MF_DEATHTRAP;
        cn->item[m++] = 0x40000000 | MF_UWATER;
        cn->item[m++] = 0x40000000 | MF_NOLAG;
        cn->item[m++] = 0x40000000 | MF_NOFIGHT;
        cn->item[m++] = 0x40000000 | MF_NOEXPIRE;

        cn->item[m++] = 0x20000000 | SPR_TUNDRA_GROUND;
        cn->item[m++] = 0x20000000 | SPR_DESERT_GROUND;
        cn->item[m++] = 0x20000000 | SPR_GROUND1;
        cn->item[m++] = 0x20000000 | SPR_WOOD_GROUND;
        cn->item[m++] = 0x20000000 | SPR_TAVERN_GROUND;
        cn->item[m++] = 0x20000000 | SPR_STONE_GROUND1;
        cn->item[m++] = 0x20000000 | SPR_STONE_GROUND2;
        cn->item[m++] = 0x20000000 | 1100;
        cn->item[m++] = 0x20000000 | 1099;
        cn->item[m++] = 0x20000000 | 1109;
        cn->item[m++] = 0x20000000 | 1118;
        cn->item[m++] = 0x20000000 | 1141;
        cn->item[m++] = 0x20000000 | 1158;
        cn->item[m++] = 0x20000000 | 1145;
        cn->item[m++] = 0x20000000 | 1014;
        cn->item[m++] = 0x20000000 | 1003;
        cn->item[m++] = 0x20000000 | 1005;
        cn->item[m++] = 0x20000000 | 1006;
        cn->item[m++] = 0x20000000 | 1007;
        cn->item[m++] = 0x20000000 | 402;
        cn->item[m++] = 0x20000000 | 500;
        cn->item[m++] = 0x20000000 | 558;
        cn->item[m++] = 0x20000000 | 596;
        break;
    case 1:
        cn->item[m++] = 0x20000000 | 520;
        cn->item[m++] = 0x20000000 | 521;
        cn->item[m++] = 0x20000000 | 522;
        cn->item[m++] = 0x20000000 | 523;
        cn->item[m++] = 0x20000000 | 524;
        cn->item[m++] = 0x20000000 | 525;
        cn->item[m++] = 0x20000000 | 526;
        cn->item[m++] = 0x20000000 | 527;
        cn->item[m++] = 0x20000000 | 528;
        cn->item[m++] = 0x20000000 | 529;
        cn->item[m++] = 0x20000000 | 530;
        cn->item[m++] = 0x20000000 | 531;
        cn->item[m++] = 0x20000000 | 532;
        cn->item[m++] = 0x20000000 | 533;
        cn->item[m++] = 0x20000000 | 534;
        cn->item[m++] = 0x20000000 | 535;
        cn->item[m++] = 0x20000000 | 536;
        cn->item[m++] = 0x20000000 | 537;
        cn->item[m++] = 0x20000000 | 538;
        cn->item[m++] = 0x20000000 | 539;
        cn->item[m++] = 0x20000000 | 540;
        cn->item[m++] = 0x20000000 | 541;
        break;
    case 2:
        cn->item[m++] = 0x20000000 | 542;
        cn->item[m++] = 0x20000000 | 543;
        cn->item[m++] = 0x20000000 | 544;
        cn->item[m++] = 0x20000000 | 545;
        cn->item[m++] = 0x20000000 | 546;
        cn->item[m++] = 0x20000000 | 547;
        cn->item[m++] = 0x20000000 | 548;
        cn->item[m++] = 0x20000000 | 549;
        cn->item[m++] = 0x20000000 | 550;
        cn->item[m++] = 0x20000000 | 551;
        cn->item[m++] = 0x20000000 | 552;
        cn->item[m++] = 0x20000000 | 553;
        cn->item[m++] = 0x20000000 | 554;
        break;
    case 3:
        cn->item[m++] = 0x20000000 | 130;
        cn->item[m++] = 0x20000000 | 131;
        cn->item[m++] = 0x20000000 | 132;
        cn->item[m++] = 0x20000000 | 133;
        cn->item[m++] = 0x20000000 | 134;
        cn->item[m++] = 0x20000000 | 135;
        cn->item[m++] = 0x20000000 | 136;
        cn->item[m++] = 0x20000000 | 137;
        cn->item[m++] = 0x20000000 | 138;
        cn->item[m++] = 0x20000000 | 139;
        cn->item[m++] = 0x20000000 | 140;
        cn->item[m++] = 0x20000000 | 141;
        cn->item[m++] = 0x20000000 | 142;
        cn->item[m++] = 0x20000000 | 143;
        cn->item[m++] = 0x20000000 | 144;
        cn->item[m++] = 0x20000000 | 145;
        break;
    case 4:
        cn->item[m++] = 0x20000000 | 170;
        cn->item[m++] = 0x20000000 | 171;
        cn->item[m++] = 0x20000000 | 172;
        cn->item[m++] = 0x20000000 | 173;
        cn->item[m++] = 0x20000000 | 174;
        cn->item[m++] = 0x20000000 | 175;
        break;
    case 331:
        cn->item[m++] = 0x40000000 | MF_INDOORS;
        cn->item[m++] = 0x20000000 | 116;
        cn->item[m++] = 0x20000000 | 117;
        cn->item[m++] = 0x20000000 | 118;

        cn->item[m++] = 0x20000000 | 704;
        /*cn->item[m++]=0x20000000|705;
		   cn->item[m++]=0x20000000|706;
		   cn->item[m++]=0x20000000|707;
		   cn->item[m++]=0x20000000|708;
		   cn->item[m++]=0x20000000|709;
		   cn->item[m++]=0x20000000|710;
		   cn->item[m++]=0x20000000|711;
		   cn->item[m++]=0x20000000|712;
		   cn->item[m++]=0x20000000|713;
		   cn->item[m++]=0x20000000|714;
		   cn->item[m++]=0x20000000|715;
		   cn->item[m++]=0x20000000|716;
		   cn->item[m++]=0x20000000|717;
		   cn->item[m++]=0x20000000|718;
		   cn->item[m++]=0x20000000|719;
		   cn->item[m++]=0x20000000|720;
		   cn->item[m++]=0x20000000|721;
		   cn->item[m++]=0x20000000|722;
		   cn->item[m++]=0x20000000|723;
		   cn->item[m++]=0x20000000|724;
		   cn->item[m++]=0x20000000|725;
		   cn->item[m++]=0x20000000|726;
		   cn->item[m++]=0x20000000|727;
		   cn->item[m++]=0x20000000|728;*/
        break;
    case 700: // black stronghold
        cn->item[m++] = 0x40000000 | MF_INDOORS;
        cn->item[m++] = 0x20000000 | 950;
        cn->item[m++] = 0x20000000 | 959;
        cn->item[m++] = 0x20000000 | 16652;
        cn->item[m++] = 0x20000000 | 16653;
        cn->item[m++] = 0x20000000 | 16654;
        cn->item[m++] = 0x20000000 | 16655;
        break;
    case 701:
        for (n = 0; n < MAXINV; n++) {
            cn->item[m++] = 0x20000000 | (n + 16430);
        }
        break;
    case 702:
        for (n = 40; n < 78; n++) {
            cn->item[m++] = 0x20000000 | (n + 16430);
        }
        break;
    case 703:
        for (n = 16584; n < 16599; n++) {
            cn->item[m++] = 0x20000000 | n;
        }
        break;
    case 704:
        for (n = 985; n < 989; n++) {
            cn->item[m++] = 0x20000000 | n;
        }
        break;
    case 705:
        cn->item[m++] = 0x20000000 | 1118;
        cn->item[m++] = 0x20000000 | 989;
        for (n = 16634; n < 16642; n++) {
            cn->item[m++] = 0x20000000 | n;
        }
        break;
    case 819:
        cn->item[m++] = 0x40000000 | MF_INDOORS;
        cn->item[m++] = 0x20000000 | 16728;
        break;
    case 900:                               // graveyard quest
        cn->item[m++] = 0x20000000 | 16933; // lost souls tile
        cn->item[m++] = 0x20000000 | 16934; // grave
        cn->item[m++] = 0x20000000 | 16937; // grave, other dir
        break;
    case 1000:
        cn->item[m++] = 0x40000000 | MF_INDOORS;
        cn->item[m++] = 0x20000000 | 1014;
        cn->item[m++] = 0x20000000 | 704;
        //cn->item[m++]=150;
        //cn->item[m++]=171;
        //cn->item[m++]=152;
        //cn->item[m++]=153;
        //cn->item[m++]=154;
        //cn->item[m++]=155;
        //cn->item[m++]=156;
        //cn->item[m++]=157;
        //cn->item[m++]=520;
        //cn->item[m++]=521;
        //cn->item[m++]=504;
        //cn->item[m++]=505;
        //cn->item[m++]=506;
        //cn->item[m++]=507;
        cn->item[m++] = 508;
        cn->item[m++] = 509;
        cn->item[m++] = 510;
        cn->item[m++] = 511;
        cn->item[m++] = 512;
        cn->item[m++] = 513;
        cn->item[m++] = 514;
        cn->item[m++] = 515;
        cn->item[m++] = 516;
        cn->item[m++] = 517;
        cn->item[m++] = 518;
        cn->item[m++] = 519;
        cn->item[m++] = 522;
        break;
    case 1001:
        cn->item[m++] = 0x40000000 | MF_INDOORS;
        cn->item[m++] = 0x20000000 | 1118;
        cn->item[m++] = 16;
        cn->item[m++] = 17;
        cn->item[m++] = 45;
        cn->item[m++] = 47;
        cn->item[m++] = 19;
        cn->item[m++] = 20;
        cn->item[m++] = 48;
        cn->item[m++] = 49;
        cn->item[m++] = 606;
        cn->item[m++] = 607;
        cn->item[m++] = 608;
        cn->item[m++] = 609;
        cn->item[m++] = 611;
        break;
    case 1002: // ice penta
        cn->item[m++] = 0x40000000 | MF_INDOORS;
        cn->item[m++] = 0x20000000 | 16670;
        cn->item[m++] = 800;
        cn->item[m++] = 801;
        cn->item[m++] = 802;
        cn->item[m++] = 803;
        cn->item[m++] = 804;
        cn->item[m++] = 805;
        cn->item[m++] = 806;
        cn->item[m++] = 807;
        cn->item[m++] = 808;
        cn->item[m++] = 809;
        cn->item[m++] = 810;
        cn->item[m++] = 811;
        cn->item[m++] = 812;
        break;
    case 1003:
        cn->item[m++] = 0x20000000 | 16980;
        break;
    case 1140:
        cn->item[m++] = 0x20000000 | 17064;
        cn->item[m++] = 0x20000000 | 17065;
        cn->item[m++] = 0x20000000 | 17066;
        cn->item[m++] = 0x20000000 | 17067;
        break;
    }

    if (x < 1) {
        x = 1;
    }

    /* fill inventory with other stuff upward from last item */
    for (n = x; n < MAXTITEM && m < 40; n++) {
        if (ItemTemplate(n)->used == USE_EMPTY) {
            continue;
        }
        if (ItemTemplate(n)->flags & IF_TAKE) {
            continue;
        }
        if (ItemTemplate(n)->driver == IDR_MINEWALL && ItemTemplate(n)->data[IDD_MINE_REBUILD] == 0) {
            continue;
        }
        if (ItemTemplate(n)->driver == IDR_STONEPILE) {
            continue;
        }
        cn->item[m] = n;
        m++;
    }

    chlog(cn.nr(), "Now in build mode %d", x);
    cn.log(3, "Build mode %d\n", x);
}

void god_build(Character cn, int x)
{
    if (!cn.is_building()) {
        // build from non-build mode: start
        if (god_build_start(cn)) {
            god_build_equip(cn, x);
        }
    } else if (!x) {
        // build 0 from build mode: stop
        cn.leave_build_mode();
    } else {
        // switch to mode x
        god_build_equip(cn, x);
    }
}
