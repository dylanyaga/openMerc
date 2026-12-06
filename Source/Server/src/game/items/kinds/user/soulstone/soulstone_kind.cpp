/*
 * SoulstoneKind (game/items/kinds/user/soulstone/soulstone_kind.h).
 */
#include "core/server.h"
#include "game/items/items.h"
#include "game/items/kinds/user/soulstone/soulstone_kind.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game/items/item_data.h"
#include "app/game.h"
#include "app/game_log.h"
#include "core/helper.h"

#define over_add(a, b) a = (((int)(a) + (int)(b) > 120) ? (120) : ((a) + (b)))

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

static void soultrans_equipment(Character cn, int in, int in2)
{
    int stren, rank, ran;

    rank = SoulstoneData(Item(in)).rank();

    while (rank) {
        stren = RANDOM(rank + 1);
        rank -= stren;

        if (Item(in2)->flags & IF_WEAPON) {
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
    case IT_REDFLOWER:
        in = soultransform(Character(cn), in, in2, IT_HEALPOTION);
        Item(in)->hp[IB_WORN] += 10;
        return 1; // red flower
    case IT_PURPLEFLOWER:
        in = soultransform(Character(cn), in, in2, IT_MANAPOTION);
        Item(in)->mana[IB_WORN] += 10;
        return 1; // purple flower
    case IT_TORCH:
        in = soulrepair(Character(cn), in, in2);
        Item(in)->max_age[1] *= 4;
        return 1; // torch
    case IT_FLASK:
        in = soultransform(Character(cn), in, in2, IT_MANAPOTION);
        return 1; // flask

    case IT_HEALPOTION:
        souldestroy(Character(cn), in);
        Item(in)->hp[IB_WORN] += 10;
        return 1; // healing potion
    case IT_MANAPOTION:
        souldestroy(Character(cn), in);
        Item(in)->mana[IB_WORN] += 10;
        return 1; // mana potion

    case IT_BRONZE_DAGGER:
    case IT_STEEL_DAGGER:
    case IT_GOLDEN_DAGGER:
    case IT_CRYSTAL_DAGGER:
    case IT_BRONZE_SWORD:
    case IT_STEEL_SWORD:
    case IT_GOLDEN_SWORD:
    case IT_CRYSTAL_SWORD:
    case IT_BRONZE_TWOHANDER:
    case IT_STEEL_TWOHANDER:
    case IT_GOLDEN_TWOHANDER:
    case IT_CRYSTAL_TWOHANDER:
    case IT_CLOTH_HELMET:
    case IT_CLOTH_CLOAK:
    case IT_CLOTH_BOOTS:
    case IT_CLOTH_ARMOR:
    case IT_CLOTH_LEGGINGS:
    case IT_CLOTH_SLEEVES:
    case IT_LEATHER_HELMET:
    case IT_LEATHER_CLOAK:
    case IT_LEATHER_ARMOR:
    case IT_LEATHER_LEGGINGS:
    case IT_LEATHER_SLEEVES:
    case IT_LEATHER_BOOTS:
    case IT_BRONZE_HELMET:
    case IT_BRONZE_CLOAK:
    case IT_BRONZE_ARMOR:
    case IT_BRONZE_LEGGINGS:
    case IT_BRONZE_SLEEVES:
    case IT_BRONZE_BOOTS:
    case IT_STEEL_HELMET:
    case IT_STEEL_CLOAK:
    case IT_STEEL_ARMOR:
    case IT_STEEL_LEGGINGS:
    case IT_STEEL_SLEEVES:
    case IT_STEEL_BOOTS:
    case IT_GOLDEN_HELMET:
    case IT_GOLDEN_CLOAK:
    case IT_GOLDEN_ARMOR:
    case IT_GOLDEN_LEGGINGS:
    case IT_GOLDEN_SLEEVES:
    case IT_GOLDEN_BOOTS:
    case IT_CRYSTAL_HELMET:
    case IT_CRYSTAL_ARMOR:
    case IT_CRYSTAL_CLOAK:
    case IT_CRYSTAL_LEGGINGS:
    case IT_CRYSTAL_SLEEVES:
    case IT_CRYSTAL_BOOTS:
    case IT_TITANIUM_HELMET:
    case IT_TITANIUM_ARMOR:
    case IT_TITANIUM_CLOAK:
    case IT_TITANIUM_LEGGINGS:
    case IT_TITANIUM_SLEEVES:
    case IT_TITANIUM_BOOTS:
    case IT_BONE_SWORD:
    case IT_TITANIUM_TWOHANDER:
    case IT_STEEL_AXE:
    case IT_BRONZE_AXE:
    case IT_GOLDEN_AXE:
    case IT_BURNING_TWOHANDER:
    case IT_TITANIUM_DAGGER:
    case IT_TITANIUM_SWORD:
    case IT_ICE_TWOHANDER:
    case IT_EMERALD_HELMET:
    case IT_EMERALD_ARMOR:
    case IT_EMERALD_CLOAK:
    case IT_EMERALD_LEGGINGS:
    case IT_EMERALD_SLEEVES:
    case IT_EMERALD_BOOTS:
        soultrans_equipment(Character(cn), in, in2);
        return 1;
    default:
        Character(cn).log(1, "Nothing happened.\n");
        return 0;
    }
}
