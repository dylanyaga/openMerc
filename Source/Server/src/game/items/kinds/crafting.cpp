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
#include <algorithm>
#include <climits>
#include <string>
#include <vector>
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

/* ---- soulstones ---- */

/* it holds this much experience now, which says its rank */
static void fill_soulstone(Item stone, unsigned int exp)
{
    const int rank = Ranks::rank_of((int)exp);

    SoulstoneData(stone).set_rank(rank);
    SoulstoneData(stone).set_exp(exp);
    format_text(stone->description, "Level %d soulstone, holding %d exp.", rank, exp);
}

Item make_soulstone(int exp)
{
    const Item stone = Item::create_or_log(IT_SOULSTONE, "make_soulstone");

    if (stone) {
        format_text(stone->name, "Soulstone");
        format_text(stone->reference, "soulstone");
        fill_soulstone(stone, (unsigned)exp);
        stone->temp = 0;
        stone->driver = IDR_SOULSTONE;
    }
    return stone;
}

static void use_up(Character c, Item it)
{
    c.release(it);
    it->used = USE_EMPTY;
}

/* stone and thing become something else */
static void soulstone_change(Character c, Item stone, Item held, const SoulstoneChange &change)
{
    use_up(c, stone);
    use_up(c, held);
    if (Item made = Item::create_or_log(change.made, "soulstone_change")) {
        made->hp[IB_WORN] += change.hitpoints;
        made->mana[IB_WORN] += change.mana;
        c.receive(made);
    }
}

/* the torch is as new, and burns four times as long */
static void soulstone_torch(Character c, Item stone, Item torch)
{
    use_up(c, stone);
    torch.rec() = ItemTemplate(torch->temp).rec();
    torch->carried = c.nr();
    torch->flags |= IF_UPDATE;
    torch->temp = 0;
    torch->max_age[1] *= 4;
}

enum {
    SOUL_HP,
    SOUL_END,
    SOUL_MANA,
    SOUL_ARMOR,
    SOUL_WEAPON,
    SOUL_ATTRIB,                         /* five, one per attribute */
    SOUL_SKILL = SOUL_ATTRIB + MAXATTRIB /* one per skill */
};

/* how much of a roll's strength a bonus can take before its requirement passes what
   the stone's user has now (no limit for armor and weapon value: they need nothing) */
static int soul_room(Character c, Item it, int bonus)
{
    int room;

    if (bonus == SOUL_HP) {
        room = (c->hp[ST_BARE] - it->hp[IB_REQUIRED]) / 25;
    } else if (bonus == SOUL_END) {
        room = (c->end[ST_BARE] - it->end[IB_REQUIRED]) / 25;
    } else if (bonus == SOUL_MANA) {
        room = (c->mana[ST_BARE] - it->mana[IB_REQUIRED]) / 25;
    } else if (bonus == SOUL_ARMOR || bonus == SOUL_WEAPON) {
        return INT_MAX;
    } else if (bonus < SOUL_SKILL) {
        room = (c->attrib[bonus - SOUL_ATTRIB][ST_BARE] - it->attrib[bonus - SOUL_ATTRIB][IB_REQUIRED]) / 3;
    } else {
        room = (c->skill[bonus - SOUL_SKILL][ST_BARE] - it->skill[bonus - SOUL_SKILL][IB_REQUIRED]) / 5;
    }
    return max(room, 0);
}

/* a bonus of this strength, with the requirement it brings */
static void add_soul_bonus(Item it, int bonus, int stren)
{
    constexpr int most_required = 120;

    if (bonus == SOUL_HP) {
        it->hp[IB_REQUIRED] += stren * 25;
        it->hp[IB_WORN] += stren * 5;
    } else if (bonus == SOUL_END) {
        it->end[IB_REQUIRED] += stren * 25;
        it->end[IB_WORN] += stren * 5;
    } else if (bonus == SOUL_MANA) {
        it->mana[IB_REQUIRED] += stren * 25;
        it->mana[IB_WORN] += stren * 5;
    } else if (bonus == SOUL_ARMOR) {
        it->armor[0] += stren / 2;
    } else if (bonus == SOUL_WEAPON) {
        it->weapon[0] += stren / 2;
    } else if (bonus < SOUL_SKILL) {
        auto &attrib = it->attrib[bonus - SOUL_ATTRIB];

        attrib[IB_REQUIRED] = min((int)attrib[IB_REQUIRED] + stren * 3, most_required);
        attrib[IB_WORN] += stren / 2;
    } else {
        auto &skill = it->skill[bonus - SOUL_SKILL];

        skill[IB_REQUIRED] = min((int)skill[IB_REQUIRED] + stren * 5, most_required);
        skill[IB_WORN] += stren;
    }
}

/* A use spends as much of the stone's rank as its user's own rank (at least one, so a
   Private can use one). Each roll takes a random part
   of that as its strength and spends it on a bonus the user can use now: hp, endurance,
   mana, an attribute, a skill they know, and armor on an armor piece or weapon value on
   a weapon. A bonus brings a requirement with it; what would pass the user's own value
   goes back for the next roll. The item asks for the rank spent, never more than the
   user's. A stone stronger than its user pays the experience a stone of the rank spent
   holds and keeps the rest. */
static void soulstone_equipment(Character c, Item stone, Item held)
{
    std::vector<int> pool = {SOUL_HP, SOUL_END, SOUL_MANA};

    for (int n = 0; n < MAXATTRIB; n++) {
        pool.push_back(SOUL_ATTRIB + n);
    }
    for (int skill : game().tables.soulstone_skills) {
        if (c->skill[skill][ST_BARE]) {
            pool.push_back(SOUL_SKILL + skill);
        }
    }
    pool.push_back(held.has(IF_WEAPON) ? SOUL_WEAPON : SOUL_ARMOR);

    const int rank = SoulstoneData(stone).rank();
    const int spent = min(rank, max(c.rank(), 1));

    for (int spend = spent; spend;) {
        const int bonus = pool[(size_t)RANDOM((int)pool.size())];
        const int stren = min(RANDOM(spend + 1), soul_room(c, held, bonus));

        spend -= stren;
        add_soul_bonus(held, bonus, stren);
    }

    held->temp = 0;
    held->flags |= IF_UPDATE | IF_IDENTIFIED | IF_NOREPAIR | IF_SOULSTONE;
    held->min_rank = max(min(spent, c.rank()), (int)held->min_rank);
    if (!held->max_damage) {
        held->max_damage = 60000;
    }
    format_text(held->description, "A %s enhanced by a rank %d soulstone.", held->name, spent);

    /* a stronger stone than its user pays what a stone of the rank spent holds and
       keeps the rest; it loses a rank only when its experience falls below one */
    const unsigned int exp = SoulstoneData(stone).exp(), cost = Ranks::start[spent - 1];

    if (spent < rank && exp > cost && Ranks::rank_of(exp - cost) > 0) {
        fill_soulstone(stone, exp - cost);
        stone->flags |= IF_UPDATE;
        c.log(1, "The soulstone enhanced the %s and still holds power.\n", held->name);
    } else {
        use_up(c, stone);
    }
}

static int soulstone_craft(Character c, Item stone, Item held)
{
    /* the names, for the log line after it worked: either item may be gone by then */
    const std::string held_name = held->name, stone_name = stone->name;
    const auto &changes = game().tables.soulstone_changes;
    const auto change = std::find_if(changes.begin(), changes.end(),
                                     [held](const SoulstoneChange &row) { return row.held == held->temp; });

    if (held->driver == IDR_SOULSTONE) {
        fill_soulstone(stone, SoulstoneData(stone).exp() + RANDOM(SoulstoneData(held).exp() + 1));
        if (SoulstoneData(stone).rank() > 20) {
            c.log(1, "That's as high as they go.\n");
        }
        use_up(c, held);
    } else if (change != changes.end()) {
        soulstone_change(c, stone, held, *change);
    } else if (held->temp == IT_TORCH) {
        soulstone_torch(c, stone, held);
    } else if (game().recipes.soulstone_equipment.count(held->temp)) { /* content: game/world/recipes.h */
        soulstone_equipment(c, stone, held);
    } else {
        c.log(1, "Nothing happened.\n");
        return 0;
    }
    chlog(c.nr(), "Added %s to %s", held_name.c_str(), stone_name.c_str());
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
