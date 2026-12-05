/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

 **************************************************************************/

/* The soulstone: transforming, repairing or destroying items and soulstones. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core/server.h"
#include "game/items/item_data.h"
#include "app/game.h"
#include "game/items/items.h"
#include "app/game_log.h"
#include "core/helper.h"

static int soultransform(Character cn, int in, int in2, int temp)
{
    cn.release(Item(in));
    cn.release(Item(in2));

    Item(in)->used = USE_EMPTY;
    Item(in2)->used = USE_EMPTY;

    in = Item::create(temp).nr();
    cn.take(Item(in));

    return in;
}

static int soulrepair(Character cn, int in, int in2)
{
    cn.release(Item(in));
    Item(in)->used = USE_EMPTY;

    Item(in2).rec() = ItemTemplate(Item(in2)->temp).rec();
    Item(in2)->carried = cn.nr();
    Item(in2)->flags |= IF_UPDATE;
    Item(in2)->temp = 0;

    return in2;
}

static void souldestroy(Character cn, int in)
{
    cn.release(Item(in));
    Item(in)->used = USE_EMPTY;
}

#define over_add(a, b) a = (((int)(a) + (int)(b) > 120) ? (120) : ((a) + (b)))

static void soultrans_equipment(Character cn, int in, int in2)
{
    int stren, rank, ran;

    rank = SoulstoneData(Item(in)).rank();

    while (rank) {
        stren = RANDOM(rank + 1);
        rank -= stren;

        if (Item(in)->flags & IF_WEAPON) {
            ran = RANDOM(27);
        } else {
            ran = RANDOM(26);
        }

        switch (ran) {
        case 0:
            Item(in2)->hp[IB_REQUIRED] += stren * 25;
            Item(in2)->hp[IB_WORN] += stren * 5;
            break;
        case 1:
            Item(in2)->mana[IB_REQUIRED] += stren * 25;
            Item(in2)->mana[IB_WORN] += stren * 5;
            break;

        case 2:
        case 3:
        case 4:
        case 5:
        case 6:
            over_add(Item(in2)->attrib[ran - 2][IB_REQUIRED], stren * 3);
            Item(in2)->attrib[ran - 2][IB_WORN] += stren / 2;
            break;

        case 7:
            over_add(Item(in2)->skill[SK_DAGGER][IB_REQUIRED], stren * 5);
            Item(in2)->skill[SK_DAGGER][IB_WORN] += stren;
            break;
        case 8:
            over_add(Item(in2)->skill[SK_SWORD][IB_REQUIRED], stren * 5);
            Item(in2)->skill[SK_SWORD][IB_WORN] += stren;
            break;
        case 9:
            over_add(Item(in2)->skill[SK_TWOHAND][IB_REQUIRED], stren * 5);
            Item(in2)->skill[SK_TWOHAND][IB_WORN] += stren;
            break;
        case 10:
            over_add(Item(in2)->skill[SK_STEALTH][IB_REQUIRED], stren * 5);
            Item(in2)->skill[SK_STEALTH][IB_WORN] += stren;
            break;
        case 11:
            over_add(Item(in2)->skill[SK_MSHIELD][IB_REQUIRED], stren * 5);
            Item(in2)->skill[SK_MSHIELD][IB_WORN] += stren;
            break;
        case 12:
            over_add(Item(in2)->skill[SK_PROTECT][IB_REQUIRED], stren * 5);
            Item(in2)->skill[SK_PROTECT][IB_WORN] += stren;
            break;
        case 13:
            over_add(Item(in2)->skill[SK_ENHANCE][IB_REQUIRED], stren * 5);
            Item(in2)->skill[SK_ENHANCE][IB_WORN] += stren;
            break;
        case 14:
            over_add(Item(in2)->skill[SK_STUN][IB_REQUIRED], stren * 5);
            Item(in2)->skill[SK_STUN][IB_WORN] += stren;
            break;
        case 15:
            over_add(Item(in2)->skill[SK_CURSE][IB_REQUIRED], stren * 5);
            Item(in2)->skill[SK_CURSE][IB_WORN] += stren;
            break;
        case 16:
            over_add(Item(in2)->skill[SK_BLESS][IB_REQUIRED], stren * 5);
            Item(in2)->skill[SK_BLESS][IB_WORN] += stren;
            break;
        case 17:
            over_add(Item(in2)->skill[SK_RESIST][IB_REQUIRED], stren * 5);
            Item(in2)->skill[SK_RESIST][IB_WORN] += stren;
            break;
        case 18:
            over_add(Item(in2)->skill[SK_BLAST][IB_REQUIRED], stren * 5);
            Item(in2)->skill[SK_BLAST][IB_WORN] += stren;
            break;
        case 19:
            over_add(Item(in2)->skill[SK_HEAL][IB_REQUIRED], stren * 5);
            Item(in2)->skill[SK_HEAL][IB_WORN] += stren;
            break;
        case 20:
            over_add(Item(in2)->skill[SK_GHOST][IB_REQUIRED], stren * 5);
            Item(in2)->skill[SK_GHOST][IB_WORN] += stren;
            break;
        case 21:
            over_add(Item(in2)->skill[SK_IMMUN][IB_REQUIRED], stren * 5);
            Item(in2)->skill[SK_IMMUN][IB_WORN] += stren;
            break;
        case 22:
            over_add(Item(in2)->skill[SK_SURROUND][IB_REQUIRED], stren * 5);
            Item(in2)->skill[SK_SURROUND][IB_WORN] += stren;
            break;
        case 23:
            over_add(Item(in2)->skill[SK_CONCEN][IB_REQUIRED], stren * 5);
            Item(in2)->skill[SK_CONCEN][IB_WORN] += stren;
            break;
        case 24:
            over_add(Item(in2)->skill[SK_WARCRY][IB_REQUIRED], stren * 5);
            Item(in2)->skill[SK_WARCRY][IB_WORN] += stren;
            break;
        case 25:
            Item(in2)->armor[0] += stren / 2;
            break;
        case 26:
            Item(in2)->weapon[0] += stren / 2;
            break;
        default:
            xlog("should never happen in soultrans_equipment()");
            break;
        }
    }

    Item(in2)->temp = 0;
    Item(in2)->flags |= IF_UPDATE | IF_IDENTIFIED | IF_NOREPAIR | IF_SOULSTONE;

    Item(in2)->min_rank = max(SoulstoneData(Item(in)).rank(), (unsigned int)Item(in2)->min_rank);

    if (!Item(in2)->max_damage) {
        Item(in2)->max_damage = 60000;
    }

    souldestroy(cn, in);

    format_text(Item(in2)->description, "A %s enhanced by a rank %d soulstone.", Item(in2)->name,
                SoulstoneData(Item(in)).rank());
}

int SoulstoneKind::use_by(Character c, Item it) const
{
    int cn = c.nr();
    int in = it.nr();
    int in2, rank;

    if (!Character(cn).sane()) {
        return 0;
    }
    if (!Item(in).sane()) {
        return 0;
    }

    if (!(in2 = Character(cn)->citem)) {
        Character(cn).log(1,
                          "Try using something with the soulstone. That is, click on the stone with an item under your "
                          "cursor.\n");
        return 0;
    }

    if (!Item(in2).sane()) {
        return 0;
    }

    if (Item(in2)->driver == IDR_SOULSTONE) {
        SoulstoneData(Item(in)).set_exp(SoulstoneData(Item(in)).exp() + (RANDOM(SoulstoneData(Item(in2)).exp() + 1)));
        rank = Ranks::rank_of(SoulstoneData(Item(in)).exp());
        SoulstoneData(Item(in)).set_rank(rank);
        format_text(Item(in)->description, "Level %d soulstone, holding %d exp.", rank, SoulstoneData(Item(in)).exp());

        if (rank > 20) {
            Character(cn).log(1, "That's as high as they go.\n");
        }

        souldestroy(Character(cn), in2);

        return 1;
    }

    switch (Item(in2)->temp) {
    case 18:
        in = soultransform(Character(cn), in, in2, 101);
        Item(in)->hp[IB_WORN] += 10;
        return 1; // red flower
    case 46:
        in = soultransform(Character(cn), in, in2, 102);
        Item(in)->mana[IB_WORN] += 10;
        return 1; // purple flower
    case 91:
        in = soulrepair(Character(cn), in, in2);
        Item(in)->max_age[1] *= 4;
        return 1; // torch
    case 100:
        in = soultransform(Character(cn), in, in2, 102);
        return 1; // flask

    case 101:
        souldestroy(Character(cn), in);
        Item(in)->hp[IB_WORN] += 10;
        return 1; // healing potion
    case 102:
        souldestroy(Character(cn), in);
        Item(in)->mana[IB_WORN] += 10;
        return 1; // mana potion

    case 27:
    case 28:
    case 29:
    case 30:
    case 31:
    case 32:
    case 33:
    case 34:
    case 35:
    case 36:
    case 37:
    case 38:
    case 39:
    case 40:
    case 41:
    case 42:
    case 43:
    case 44:
    case 51:
    case 52:
    case 53:
    case 54:
    case 55:
    case 56:
    case 57:
    case 58:
    case 59:
    case 60:
    case 61:
    case 62:
    case 63:
    case 64:
    case 65:
    case 66:
    case 67:
    case 68:
    case 69:
    case 70:
    case 71:
    case 72:
    case 73:
    case 74:
    case 75:
    case 76:
    case 77:
    case 78:
    case 79:
    case 80:
    case 94:
    case 95:
    case 96:
    case 97:
    case 98:
    case 99:
    case 116:
    case 125:
    case 158:
    case 501:
    case 502:
    case 503:
    case 523:
    case 524:
    case 813:
    case 981:
    case 982:
    case 983:
    case 984:
    case 985:
    case 986:
        soultrans_equipment(Character(cn), in, in2);
        return 1;
    default:
        Character(cn).log(1, "Nothing happened.\n");
        return 0;
    }
}
