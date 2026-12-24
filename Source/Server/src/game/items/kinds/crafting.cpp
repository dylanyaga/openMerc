/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/*
 * Item kinds (game/items/kinds/item_kind.h): crafting, an item used with
 * another one in the hand to make something (CraftingKind), and the stone
 * with the sword.
 */
#include "core/server.h"
#include "game/items/kinds/kinds.h"
#include "game/world/recipes.h"
#include "app/game.h"
#include "app/game_log.h"
#include "game/items/items.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game/items/item_data.h"
#include <climits>
#include <iterator>
#include <string>
#include "core/helper.h"

namespace {

/* with nothing (or money) in the hand it is alone(); carried, it is craft()
   with what the hand holds; on the ground it refuses */
class CraftingKind final : public ItemKind {
  public:
    struct Parts {
        int (*craft)(Character c, Item it, Item held);
        /* nullptr: "What do you want to do with it?" */
        int (*alone)(Character c, Item it) = nullptr;
        void (*look)(Character c, Item it) = nullptr;
    };
    explicit CraftingKind(const Parts &p);
    bool needs_user() const override
    {
        return true;
    }
    int use(Character c, Item it) const override;
    void look(Character c, Item it) const override
    {
        p_.look ? p_.look(c, it) : ItemKind::look(c, it);
    }

  private:
    Parts p_;
};

} // namespace

static bool on_ground(Character c, Item it);

int CraftingKind::use(Character c, Item it) const
{
    if (!c) {
        return 0;
    }
    if (!c.sane() || !it.sane()) {
        return 0;
    }

    Item held = c.hand().item(); /* none for money in the hand */
    if (!held) {
        return p_.alone(c, it);
    }
    if (!held.sane()) {
        return 0;
    }
    if (on_ground(c, it)) {
        return 0;
    }
    return p_.craft(c, it, held);
}

static int ask_what(Character c, Item)
{
    c.log(0, "What do you want to do with it?\n");
    return 0;
}

/* true (and c is told) when it lies on the ground */
static bool on_ground(Character c, Item it)
{
    if (it->carried) {
        return false;
    }
    c.log(0, "Too difficult to do on the ground.\n");
    return true;
}

CraftingKind::CraftingKind(const Parts &p) : p_(p)
{
    if (!p_.alone) {
        p_.alone = ask_what;
    }
}

/* it and held (if any) used up, the template r made and given to c; false: there is no such template, nothing is used
   up. They go first: with the item store full they make room for the result */
static bool make(Character c, Item it, Item held, int r)
{
    if (!ItemTemplate(r).sane()) {
        return false;
    }
    if (held) {
        held->used = USE_EMPTY;
        c.hand().clear();
    }

    c.release(it);
    it->used = USE_EMPTY;

    Item made = Item::create_or_log(r, "crafting");
    if (made) {
        made->flags |= IF_UPDATE;
        c.receive(made);
    }
    return true;
}

/* a recipe: result names the template it and held make (0 when they don't go
   together; it says why, if anything), the rest is the same for all */
template <int (*result)(Character c, Item it, Item held)> static int recipe(Character c, Item it, Item held)
{
    int r = result(c, it, held);
    if (!r) {
        return 0;
    }

    const std::string held_name = held->name, name = it->name; /* both are used up when it is made */

    if (!make(c, it, held, r)) {
        return 0;
    }
    chlog(c.nr(), "Added %s to %s", held_name.c_str(), name.c_str());

    return 1;
}

/* the template b's row for base and ingredient makes; 0 after telling c the
   row's refusal, or without a row the book's miss text, if any */
static int look_up(Character c, const RecipeBook &b, int base, int ingredient)
{
    const RecipeBook::Row *row = b.find(base, ingredient);
    const std::string &told = row ? row->refusal : b.miss;

    if (!told.empty()) {
        c.log(b.font, "%s", told.c_str());
    }
    return row ? row->result : 0;
}

/* a recipe whose pairs are content: a book of game().recipes (content/recipes/) */
template <RecipeBook Recipes::*book> static int from_book(Character c, Item it, Item held)
{
    return look_up(c, game().recipes.*book, it->temp, held->temp);
}

static int nothing_happens(Character c, Item)
{
    c.log(1, "Nothing happens.\n");
    return 0;
}

/* nothing (or money) in the hand: a piece of gold or silver turns into a
   plain ring */
static int polish(Character c, Item it)
{
    if (on_ground(c, it)) {
        return 0;
    }

    int r = look_up(c, game().recipes.polish, it->temp, 0);
    if (!r) {
        return 0;
    }

    const std::string name = it->name;

    if (!make(c, it, Item(), r)) {
        return 0;
    }
    chlog(c.nr(), "Polished %s", name.c_str());

    return 1;
}

static int necklace_result(Character c, Item it, Item tooth)
{
    if (tooth->temp != IT_LIZARDTOOTH) {
        c.log(0, "Sorry?\n");
        return 0;
    }

    if (it->temp >= NecklaceData(it).maxtemp()) {
        c.log(0, "It won't fit anymore.\n");
        return 0;
    }

    return it->temp + 1;
}

/* CS, 991127: assemble lab8 key */
static int lab8_key_result(Character c, Item it, Item part)
{
    // data[0] = matching key part
    // data[1] = resulting key part
    // data[2] = (optional) other matching key part
    // data[3] = (optional) other resulting key part

    int result = 0;

    // Check for one of the 1 or 2 matching parts
    if (Lab8KeyData(it).fits1() == part->temp) {
        result = Lab8KeyData(it).result1();
    }
    if (Lab8KeyData(it).fits2() == part->temp) {
        result = Lab8KeyData(it).result2();
    }
    if (result == 0) {
        c.log(0, "Those don't fit together.\n");
    }
    return result;
}

static int eye_collector_craft(Character c, Item it, Item eye)
{
    int n;

    for (n = 0; n < 9; n++) {
        if (it.data(n) && it.data(n) == eye->temp) {
            break;
        }
    }
    if (n == 9) {
        c.log(0, "This doesnt fit.\n");
        return 0;
    }

    chlog(c.nr(), "Added %s to %s", eye->name, it->name);

    it.set_data(n, 0);
    it->sprite[0]++;
    it->flags |= IF_UPDATE;
    it->temp = 0;

    eye->used = USE_EMPTY;
    c.hand().clear();

    for (n = 0; n < 9; n++) {
        if (it.data(n)) {
            break;
        }
    }
    if (n == 9) {
        Item done = Item::create_or_log(EyeCollectorData(it).result(), "eye collector");
        if (!done) {
            return 1;
        }
        done->flags |= IF_UPDATE;

        c.release(it);
        it->used = USE_EMPTY;

        c.receive(done);
    }

    return 1;
}

static void eye_collector_look(Character c, Item it)
{
    int n;

    c.log(1, "%s\n", it->description);

    for (n = 0; n < 9; n++) {
        if (it.data(n)) {
            c.log(1, "The slot for a %s is free.\n", ItemTemplate(it.data(n))->name);
        }
    }
}

#define over_add(a, b) a = (((int)(a) + (int)(b) > 120) ? (120) : ((a) + (b)))

static int soultransform(Character cn, int in, int in2, int temp)
{
    cn.release(Item(in));
    cn.release(Item(in2));

    Item(in)->used = USE_EMPTY;
    Item(in2)->used = USE_EMPTY;

    Item made = Item::create_or_log(temp, "soultransform");
    if (made) {
        cn.receive(made);
    }

    return made.nr();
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

static int soulstone_craft(Character c, Item it, Item held)
{
    int cn = c.nr();
    int in = it.nr();
    int in2 = held.nr();
    int rank;

    /* the names, for the log line after it worked: either item may be gone by then */
    std::string held_name = Item(in2)->name, stone_name = Item(in)->name;

    if (Item(in2)->driver == IDR_SOULSTONE) {
        SoulstoneData(Item(in)).set_exp(SoulstoneData(Item(in)).exp() + (RANDOM(SoulstoneData(Item(in2)).exp() + 1)));
        rank = Ranks::rank_of(SoulstoneData(Item(in)).exp());
        SoulstoneData(Item(in)).set_rank(rank);
        format_text(Item(in)->description, "Level %d soulstone, holding %d exp.", rank, SoulstoneData(Item(in)).exp());

        if (rank > 20) {
            Character(cn).log(1, "That's as high as they go.\n");
        }

        souldestroy(Character(cn), in2);

        chlog(cn, "Added %s to %s", held_name.c_str(), stone_name.c_str());
        return 1;
    }

    switch (Item(in2)->temp) {
    case IT_REDFLOWER:
        in = soultransform(Character(cn), in, in2, IT_HEALPOTION);
        if (in) {
            Item(in)->hp[IB_WORN] += 10;
        }
        break; // red flower
    case IT_PURPLEFLOWER:
        in = soultransform(Character(cn), in, in2, IT_MANAPOTION);
        if (in) {
            Item(in)->mana[IB_WORN] += 10;
        }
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

    default: /* the equipment it can enhance is content (game/world/recipes.h) */
        if (!game().recipes.soulstone_equipment.count(Item(in2)->temp)) {
            Character(cn).log(1, "Nothing happened.\n");
            return 0;
        }
        soultrans_equipment(Character(cn), in, in2);
        break;
    }

    chlog(cn, "Added %s to %s", held_name.c_str(), stone_name.c_str());
    return 1;
}

/* nothing (or money) in the hand */
static int soulstone_alone(Character c, Item)
{
    c.log(1, "Try using something with the soulstone. That is, click on the stone with an item under your cursor.\n");
    return 0;
}

static int stone_sword_use(Character c, Item it)
{
    int n;
    if (it->active) {
        return 0;
    }

    n = StoneSwordData(it).template_nr();

    if (n <= 0 || n >= MAXTITEM) {
        return 0;
    }

    if (c->attrib[AT_STREN][ST_TOTAL] < 100) {
        c.log(0, "You're not strong enough.\n");
        return 0;
    }

    Item sword = Item::create_or_log(n, "stone_sword_use");
    if (!sword) {
        return 0;
    }

    chlog(c.nr(), "Got %s from %s", sword->name, it->name);

    c.receive(sword);
    c.log(1, "You got a %s.\n", sword->reference);

    return 1;
}

namespace {

/* flasks and potions: mixing */
const CraftingKind potion{{.craft = recipe<from_book<&Recipes::potion>>}};
/* gold/silver ring and pieces: build a ring, polish a piece */
const CraftingKind ring_part{{.craft = recipe<from_book<&Recipes::ring>>, .alone = polish}};
/* part of an amulet */
const CraftingKind amulet_part{{.craft = recipe<from_book<&Recipes::amulet>>, .alone = nothing_happens}};
/* leather necklace + lizard's teeth */
const CraftingKind necklace{{.craft = recipe<necklace_result>}};
/* lab 8 key parts */
const CraftingKind lab8_key{{.craft = recipe<lab8_key_result>, .alone = nothing_happens}};
/* ratling / greenling eye collector (item_crafting.cpp, item_look.cpp) */
const CraftingKind eye_collector{{.craft = eye_collector_craft, .look = eye_collector_look}};
/* soulstones (item_soulstone.cpp) */
const CraftingKind soulstone{{.craft = soulstone_craft, .alone = soulstone_alone}};
/* the stone with the sword (item_crafting.cpp) */
const UserKind stone_sword{{.use_by = stone_sword_use}};
} // namespace

const ItemKind &potion_kind = potion;
const ItemKind &ring_part_kind = ring_part;
const ItemKind &amulet_part_kind = amulet_part;
const ItemKind &necklace_kind = necklace;
const ItemKind &lab8_key_kind = lab8_key;
const ItemKind &eye_collector_kind = eye_collector;
const ItemKind &soulstone_kind = soulstone;
const ItemKind &stone_sword_kind = stone_sword;
