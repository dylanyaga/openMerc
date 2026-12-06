/*
 * SoulstoneKind (game/items/kinds/user/crafting/soulstone/soulstone_kind.h).
 */
#include "core/server.h"
#include "game/items/items.h"
#include "game/items/kinds/user/crafting/soulstone/soulstone_kind.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <climits>
#include <iterator>
#include <string>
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

/* the skills a soulstone can raise, in roll order after hp, mana and the five attributes */
static const int soul_skills[] = {SK_DAGGER,  SK_SWORD, SK_TWOHAND, SK_STEALTH,  SK_MSHIELD, SK_PROTECT,
                                  SK_ENHANCE, SK_STUN,  SK_CURSE,   SK_BLESS,    SK_RESIST,  SK_BLAST,
                                  SK_HEAL,    SK_GHOST, SK_IMMUN,   SK_SURROUND, SK_CONCEN,  SK_WARCRY};
enum {
    SOUL_HP,
    SOUL_END,
    SOUL_MANA,
    SOUL_ATTRIB,                          /* five, one per attribute */
    SOUL_SKILL = SOUL_ATTRIB + MAXATTRIB, /* one per soul_skills[] */
    SOUL_ARMOR = SOUL_SKILL + (int)std::size(soul_skills),
    SOUL_WEAPON,
    SOUL_MAX
};

/* how much of a roll's strength a bonus can take before its requirement passes what
   the stone's user has now (no limit for armor and weapon value: they need nothing) */
static int soul_room(Character cn, Item it, int ran)
{
    int room;

    if (ran == SOUL_HP) {
        room = (cn->hp[ST_BARE] - it->hp[IB_REQUIRED]) / 25;
    } else if (ran == SOUL_END) {
        room = (cn->end[ST_BARE] - it->end[IB_REQUIRED]) / 25;
    } else if (ran == SOUL_MANA) {
        room = (cn->mana[ST_BARE] - it->mana[IB_REQUIRED]) / 25;
    } else if (ran < SOUL_SKILL) {
        room = (cn->attrib[ran - SOUL_ATTRIB][ST_BARE] - it->attrib[ran - SOUL_ATTRIB][IB_REQUIRED]) / 3;
    } else if (ran < SOUL_ARMOR) {
        int sk = soul_skills[ran - SOUL_SKILL];
        room = (cn->skill[sk][ST_BARE] - it->skill[sk][IB_REQUIRED]) / 5;
    } else {
        return INT_MAX;
    }
    return max(room, 0);
}

/* A use spends as much of the stone's rank as its user's own rank (at least one, so a
   Private can use one). Each roll takes a random part
   of that as its strength and spends it on a bonus the user can use now: hp, endurance,
   mana, an attribute, a skill they know, and armor on an armor piece or weapon value on
   a weapon. A bonus brings a requirement with it; what would pass the user's own value
   goes back for the next roll. The item asks for the rank spent, never more than the
   user's. A stone stronger than its user pays the experience a stone of the rank spent
   holds and keeps the rest. */
static void soultrans_equipment(Character cn, int in, int in2)
{
    int stren, spend, ran, n;
    int pool[SOUL_MAX];
    int rank = SoulstoneData(Item(in)).rank();

    n = 0;
    pool[n++] = SOUL_HP;
    pool[n++] = SOUL_END;
    pool[n++] = SOUL_MANA;
    for (int m = 0; m < MAXATTRIB; m++) {
        pool[n++] = SOUL_ATTRIB + m;
    }
    for (int m = 0; m < (int)std::size(soul_skills); m++) {
        if (cn->skill[soul_skills[m]][ST_BARE]) {
            pool[n++] = SOUL_SKILL + m;
        }
    }
    if (Item(in2)->flags & IF_WEAPON) {
        pool[n++] = SOUL_WEAPON;
    } else {
        pool[n++] = SOUL_ARMOR;
    }

    int spent = min(rank, max(cn.rank(), 1));

    for (spend = spent; spend;) {
        ran = pool[RANDOM(n)];
        stren = min(RANDOM(spend + 1), soul_room(cn, Item(in2), ran));
        spend -= stren;

        if (ran == SOUL_HP) {
            Item(in2)->hp[IB_REQUIRED] += stren * 25;
            Item(in2)->hp[IB_WORN] += stren * 5;
        } else if (ran == SOUL_END) {
            Item(in2)->end[IB_REQUIRED] += stren * 25;
            Item(in2)->end[IB_WORN] += stren * 5;
        } else if (ran == SOUL_MANA) {
            Item(in2)->mana[IB_REQUIRED] += stren * 25;
            Item(in2)->mana[IB_WORN] += stren * 5;
        } else if (ran < SOUL_SKILL) {
            over_add(Item(in2)->attrib[ran - SOUL_ATTRIB][IB_REQUIRED], stren * 3);
            Item(in2)->attrib[ran - SOUL_ATTRIB][IB_WORN] += stren / 2;
        } else if (ran < SOUL_ARMOR) {
            int sk = soul_skills[ran - SOUL_SKILL];
            over_add(Item(in2)->skill[sk][IB_REQUIRED], stren * 5);
            Item(in2)->skill[sk][IB_WORN] += stren;
        } else if (ran == SOUL_ARMOR) {
            Item(in2)->armor[0] += stren / 2;
        } else {
            Item(in2)->weapon[0] += stren / 2;
        }
    }

    Item(in2)->temp = 0;
    Item(in2)->flags |= IF_UPDATE | IF_IDENTIFIED | IF_NOREPAIR | IF_SOULSTONE;

    Item(in2)->min_rank = max(min(spent, cn.rank()), (int)Item(in2)->min_rank);

    if (!Item(in2)->max_damage) {
        Item(in2)->max_damage = 60000;
    }

    format_text(Item(in2)->description, "A %s enhanced by a rank %d soulstone.", Item(in2)->name, spent);

    /* a stronger stone than its user pays what a stone of the rank spent holds and
       keeps the rest; it loses a rank only when its experience falls below one */
    unsigned int exp = SoulstoneData(Item(in)).exp(), cost = Ranks::start[spent - 1];
    if (spent < rank && exp > cost && Ranks::rank_of(exp - cost) > 0) {
        rank = Ranks::rank_of(exp - cost);
        SoulstoneData(Item(in)).set_rank(rank);
        SoulstoneData(Item(in)).set_exp(exp - cost);
        format_text(Item(in)->description, "Level %d soulstone, holding %d exp.", rank, SoulstoneData(Item(in)).exp());
        Item(in)->flags |= IF_UPDATE;
        cn.log(1, "The soulstone enhanced the %s and still holds power.\n", Item(in2)->name);
    } else {
        souldestroy(cn, in);
    }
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

    if (!(in2 = Character(cn)->citem) || (in2 & 0x80000000)) {
        Character(cn).log(1,
                          "Try using something with the soulstone. That is, click on the stone with an item under your "
                          "cursor.\n");
        return 0;
    }

    if (!Item(in2).sane()) {
        return 0;
    }

    if (it->carried == 0) {
        c.log(0, "Too difficult to do on the ground.\n");
        return 0;
    }

    /* the names, for the log line after it worked: either item may be gone by then */
    std::string held = Item(in2)->name, stone = Item(in)->name;

    if (Item(in2)->driver == IDR_SOULSTONE) {
        SoulstoneData(Item(in)).set_exp(SoulstoneData(Item(in)).exp() + (RANDOM(SoulstoneData(Item(in2)).exp() + 1)));
        rank = Ranks::rank_of(SoulstoneData(Item(in)).exp());
        SoulstoneData(Item(in)).set_rank(rank);
        format_text(Item(in)->description, "Level %d soulstone, holding %d exp.", rank, SoulstoneData(Item(in)).exp());

        if (rank > 20) {
            Character(cn).log(1, "That's as high as they go.\n");
        }

        souldestroy(Character(cn), in2);

        chlog(cn, "Added %s to %s", held.c_str(), stone.c_str());
        return 1;
    }

    switch (Item(in2)->temp) {
    case IT_REDFLOWER:
        in = soultransform(Character(cn), in, in2, IT_HEALPOTION);
        Item(in)->hp[IB_WORN] += 10;
        break; // red flower
    case IT_PURPLEFLOWER:
        in = soultransform(Character(cn), in, in2, IT_MANAPOTION);
        Item(in)->mana[IB_WORN] += 10;
        break; // purple flower
    case IT_TORCH:
        in = soulrepair(Character(cn), in, in2);
        Item(in)->max_age[1] *= 4;
        break; // torch
    case IT_FLASK:
        in = soultransform(Character(cn), in, in2, IT_MANAPOTION);
        break; // flask

    case IT_HEALPOTION:
        soultransform(Character(cn), in, in2, IT_GREATERHEAL);
        break; // healing potion
    case IT_MANAPOTION:
        soultransform(Character(cn), in, in2, IT_GREATERMANA);
        break; // mana potion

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
        break;
    default:
        Character(cn).log(1, "Nothing happened.\n");
        return 0;
    }

    chlog(cn, "Added %s to %s", held.c_str(), stone.c_str());
    return 1;
}
