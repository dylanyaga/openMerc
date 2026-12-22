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
 * Item kinds (game/items/kinds/item_kind.h): what calls up creatures, and the crystal.
 */
#include "core/server.h"
#include "game/items/kinds/kinds.h"
#include "game/items/items.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game/items/item_data.h"
#include "core/helper.h"
#include "Common/raise_cost.h"
#include "app/game_log.h"
#include "game/effects/effect_kind.h"

namespace {

/* huge skull, golden candle: spawn NPCs (item_spawn.cpp) */
class SpawnKind final : public ItemKind {
  public:
    int use(Character c, Item it) const override;
};

} // namespace

int chosen_spawn_template(Item it)
{
    int picks[IDD_CHOICE_LAST - IDD_CHOICE1ST + 1];
    int count = 0;

    const bool nest = it->driver == IDR_SPIDERWEB || it->driver == IDR_GREENBALL;
    const int last = nest ? IDD_NEST_CHOICE_LAST : IDD_CHOICE_LAST;

    for (int n = IDD_CHOICE1ST; n <= last; n++) {
        const int t = (int)it->data[n];

        if (t > 0 && t < MAXTCHARS && CharTemplate(t)->used != USE_EMPTY) {
            picks[count++] = t;
        }
    }
    return count ? picks[RANDOM(count)] : 0;
}

int SpawnKind::use(Character c, Item it) const
{
    int in2, temp;

    if (it->active) {
        return 0;
    }

    if (c.nr() && SpawnData(it).needs()) {
        if (!(in2 = c.hand().item().nr())) {
            return 0;
        }
        if (Item(in2)->temp != SpawnData(it).needs()) {
            return 0;
        }
        Item(in2)->used = USE_EMPTY;
        c.hand().clear();
    }

    if ((temp = SpawnData(it).template_nr()) != 0) {
        fx_add_effect(FX_RESPAWNTIMER, seconds(10), CharTemplate(temp)->x, CharTemplate(temp)->y, temp);
    }

    return 1;
}

namespace {

/* skulls (mine respawn) (item_spawn.cpp) */
class SkullKind final : public ItemKind {
  public:
    int use(Character c, Item it) const override;
};

} // namespace

int SkullKind::use(Character c, Item it) const
{
    int group, n, cnt, m, tmp, in2, maxcnt;

    group = SkullData(it).group();
    tmp = SkullData(it).template_nr();
    maxcnt = SkullData(it).max();

    for (n = 3; n < 10; n++) {
        if ((m = it.data(n)) == 0) {
            break;
        }
        if ((in2 = Tile(m)->it) == 0) {
            return 0;
        }
        if (Item(in2)->driver != IDR_MINEWALLFAST) {
            return 0;
        }
    }

    for (n = 1, cnt = 0; n < MAXCHARS; n++) {
        if (Character(n)->used == USE_ACTIVE && !Character(n).is_body() && Character(n)->any.group == group) {
            cnt++;
        }
    }

    if (cnt > maxcnt) {
        return 0;
    }

    Character monster = Npc::spawn(tmp, 0);
    if (!monster.place_near(it->x, it->y)) {
        xlog("mine_respawn (%d,%d): drop_char failed", it->x, it->y);
        monster->used = USE_EMPTY;
        return 0;
    }

    monster.update();

    return 1;
}

namespace {

/* grave (item_spawn.cpp) */
class GraveKind final : public ItemKind {
  public:
    int use(Character c, Item it) const override;
};

} // namespace

int GraveKind::use(Character c, Item it) const
{
    int cc;

    // get previously spawned character
    cc = GraveData(it).spawned();
    // still alive? then don't spawn new one
    if (Character(cc)->npc_state.spawned_by == it.nr() && !Character(cc).is_body() && Character(cc)->used) {
        return 1;
    }

    const int chosen = chosen_spawn_template(it);
    cc = Npc::spawn(chosen ? chosen : CT_UNDEAD, 0).nr();
    if (!Character(cc).place_near(it->x, it->y)) {
        Character(cc).destroy_items();
        Character(cc)->used = USE_EMPTY;
        return 1;
    }

    // create link between item and character
    Character(cc)->npc_state.spawned_by = it.nr();
    GraveData(it).set_spawned(cc);

    return 1;
}

namespace {

/* green crystal (item_spawn.cpp) */
class CrystalKind final : public ItemKind {
  public:
    int use(Character c, Item it) const override;
};

} // namespace

/* max(50, min(cap, base * 5 + RANDOM(50))) exactly as the old min/max
   macros computed it. They evaluated their arguments once to compare and
   again for the result, so RANDOM(50) is rolled up to four times and the
   value kept is not always the one compared. Legacy behaviour, kept on
   purpose: a fix (one roll) changes the spawned NPCs, as its own change. */
static int crystal_points(int cap, int base)
{
    auto capped = [&]() {
        return cap < base * 5 + RANDOM(50) ? cap : base * 5 + RANDOM(50);
    };

    return 50 > capped() ? 50 : capped();
}

namespace {

/* the armour a creature of the Random Dungeon wears, by the lower of the two it needs (agility and
   strength each at least this): the first row it qualifies for (head, body, arms, legs, feet, cloak) */
struct ArmorTier {
    int min_agil_and_stren;
    int piece[6];
};

const ArmorTier armor_tiers[] = {
        {90,
         {IT_TITANIUM_HELMET, IT_TITANIUM_ARMOR, IT_TITANIUM_SLEEVES, IT_TITANIUM_LEGGINGS, IT_TITANIUM_BOOTS,
          IT_TITANIUM_CLOAK}},
        {72,
         {IT_CRYSTAL_HELMET, IT_CRYSTAL_ARMOR, IT_CRYSTAL_SLEEVES, IT_CRYSTAL_LEGGINGS, IT_CRYSTAL_BOOTS,
          IT_CRYSTAL_CLOAK}},
        {40,
         {IT_GOLDEN_HELMET, IT_GOLDEN_ARMOR, IT_GOLDEN_SLEEVES, IT_GOLDEN_LEGGINGS, IT_GOLDEN_BOOTS, IT_GOLDEN_CLOAK}},
        {24, {IT_STEEL_HELMET, IT_STEEL_ARMOR, IT_STEEL_SLEEVES, IT_STEEL_LEGGINGS, IT_STEEL_BOOTS, IT_STEEL_CLOAK}},
        {16,
         {IT_BRONZE_HELMET, IT_BRONZE_ARMOR, IT_BRONZE_SLEEVES, IT_BRONZE_LEGGINGS, IT_BRONZE_BOOTS, IT_BRONZE_CLOAK}},
        {12,
         {IT_LEATHER_HELMET, IT_LEATHER_ARMOR, IT_LEATHER_SLEEVES, IT_LEATHER_LEGGINGS, IT_LEATHER_BOOTS,
          IT_LEATHER_CLOAK}},
        {10, {IT_CLOTH_HELMET, IT_CLOTH_ARMOR, IT_CLOTH_SLEEVES, IT_CLOTH_LEGGINGS, IT_CLOTH_BOOTS, IT_CLOTH_CLOAK}},
};

const int armor_slots[6] = {WN_HEAD, WN_BODY, WN_ARMS, WN_LEGS, WN_FEET, WN_CLOAK};

/* the weapon it wields: the first row whose skill, agility and strength it reaches */
struct WeaponTier {
    int skill;
    int min_skill, min_agil, min_stren;
    int weapon;
};

const WeaponTier weapon_tiers[] = {
        {SK_TWOHAND, 60, 50, 75, IT_TITANIUM_TWOHANDER}, {SK_TWOHAND, 45, 40, 60, IT_CRYSTAL_TWOHANDER},
        {SK_TWOHAND, 30, 30, 40, IT_GOLDEN_TWOHANDER},   {SK_TWOHAND, 15, 20, 24, IT_STEEL_TWOHANDER},
        {SK_TWOHAND, 1, 10, 12, IT_BRONZE_TWOHANDER},    {SK_SWORD, 60, 32, 56, IT_TITANIUM_SWORD},
        {SK_SWORD, 45, 24, 48, IT_CRYSTAL_SWORD},        {SK_SWORD, 30, 16, 32, IT_GOLDEN_SWORD},
        {SK_SWORD, 15, 12, 16, IT_STEEL_SWORD},          {SK_SWORD, 1, 8, 8, IT_BRONZE_SWORD},
        {SK_DAGGER, 60, 30, 18, IT_TITANIUM_DAGGER},     {SK_DAGGER, 45, 24, 14, IT_CRYSTAL_DAGGER},
        {SK_DAGGER, 30, 16, 10, IT_GOLDEN_DAGGER},       {SK_DAGGER, 15, 12, 8, IT_STEEL_DAGGER},
        {SK_DAGGER, 1, 1, 1, IT_BRONZE_DAGGER},
};

void equip_with_armor_and_weapon(Character monster)
{
    int tmp;

    for (const ArmorTier &t : armor_tiers) {
        if (monster->attrib[AT_AGIL][ST_BARE] >= t.min_agil_and_stren &&
            monster->attrib[AT_STREN][ST_BARE] >= t.min_agil_and_stren) {
            for (int i = 0; i < 6; i++) {
                tmp = monster->worn[armor_slots[i]] = Item::create_for(t.piece[i], monster).nr();
                Item(tmp)->carried = monster.nr();
            }
            break;
        }
    }

    for (const WeaponTier &t : weapon_tiers) {
        if (monster->skill[t.skill][ST_BARE] >= t.min_skill && monster->attrib[AT_AGIL][ST_BARE] >= t.min_agil &&
            monster->attrib[AT_STREN][ST_BARE] >= t.min_stren) {
            tmp = monster->worn[WN_RHAND] = Item::create_for(t.weapon, monster).nr();
            Item(tmp)->carried = monster.nr();
            break;
        }
    }
}

/* attributes, skills and the three pools of a new creature, from its base (0-99) */
void scale_to_base(Character monster, int base)
{
    int n, tmp;

    for (n = 0; n < MAXATTRIB; n++) {
        tmp = base + RANDOM(15);
        tmp = tmp * 3 / max(1, monster->attrib[n][ST_DIFFICULTY]);
        monster->attrib[n][ST_BARE] = max(10, min(monster->attrib[n][ST_MAX], tmp));
    }

    for (n = 0; n < MAXSKILL; n++) {
        tmp = base + RANDOM(15);
        tmp = tmp * 3 / max(1, monster->skill[n][ST_DIFFICULTY]);
        if (monster->skill[n][ST_MAX]) {
            monster->skill[n][ST_BARE] = min(monster->skill[n][ST_MAX], tmp);
        }
    }

    monster->hp[ST_BARE] = crystal_points(monster->hp[ST_MAX], base);
    monster->end[ST_BARE] = crystal_points(monster->end[ST_MAX], base);
    monster->mana[ST_BARE] = crystal_points(monster->mana[ST_MAX], base);
}

/* what a creature's attributes, pools and skills cost to raise: its experience */
int experience_of(Character monster)
{
    int pts = 0, m, z;

    // calculate experience
    for (z = 0; z < MAXATTRIB; z++) {
        for (m = 10; m < monster->attrib[z][ST_BARE]; m++) {
            pts += RaiseCost::attrib(m, 3);
        }
    }

    for (m = 50; m < monster->hp[ST_BARE]; m++) {
        pts += RaiseCost::hp(m, 3);
    }

    for (m = 50; m < monster->end[ST_BARE]; m++) {
        pts += RaiseCost::end(m, 2);
    }

    for (m = 50; m < monster->mana[ST_BARE]; m++) {
        pts += RaiseCost::mana(m, 3);
    }

    for (z = 0; z < MAXSKILL; z++) {
        for (m = 1; m < monster->skill[z][ST_BARE]; m++) {
            pts += RaiseCost::skill(m, 2);
        }
    }

    return pts;
}

/* now and then a creature carries something (a potion, a gem, a rare find) */
void maybe_carry_loot(Character monster, int base)
{
    int tmp;

    if (RANDOM(30) == 0 && base > 5) {
        monster.take(Item(tmp = Item::create(RANDOM(2) + 273).nr()));
        xlog("  got %s", Item(tmp)->name);
    }

    if (RANDOM(60) == 0 && base > 15) {
        monster.take(Item(tmp = Item::create(RANDOM(2) + 192).nr()));
        xlog("  got %s", Item(tmp)->name);
    }

    if (RANDOM(150) == 0 && base > 20) {
        monster.take(Item(tmp = Item::create(RANDOM(9) + 181).nr()));
        xlog("  got %s", Item(tmp)->name);
    }
}

} // namespace

static int use_crystal_sub(Item it)
{
    int group, n, cnt, base, m, tmp, sbase, miss = 0;
    static int temps[6] = {CT_MERCENARY_M, CT_HARAKIM_M,     CT_MERCENARY_F,
                           CT_HARAKIM_F,   CT_SKELETON_RACE, CT_GHOST_RACE}; // (sic: not templars)
    int baseg[20] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};

    group = CrystalData(it).group();

    for (n = 1, cnt = 0; n < MAXCHARS; n++) {
        if (Character(n)->used == USE_ACTIVE && !Character(n).is_body() && Character(n)->any.group == group) {
            base = Character(n)->npc_state.spawned_by;
            if (base > 99) {
                base = 99;
            }
            baseg[base / 5]++;
            cnt++;
        }
    }

    miss = CrystalData(it).count() - cnt;
    if (miss <= 0) {
        return 0;
    }

    for (n = 0, sbase = 0, tmp = 999; n < 20; n++) {
        if (baseg[n] < tmp) {
            tmp = baseg[n];
            sbase = n;
        }
    }

    xlog("Randoms: smallest base is %d with %d (miss=%d)", sbase, tmp, miss);

    const int chosen = chosen_spawn_template(it);
    tmp = chosen ? chosen : temps[RANDOM(6)];

    Character monster = Character::create(tmp, 0);
    if (!monster.place_near(it->x, it->y)) {
        xlog("use_crystal (%d,%d): drop_char failed", it->x, it->y);
        monster->used = USE_EMPTY;
        return 0;
    }

    monster->any.group = group;

    do {
        m = RANDOM(64) + 128 + (RANDOM(64) + 64) * MAPX;
    } while (!Tile(m).can_enter());

    monster->goto_x = m % MAPX;
    monster->goto_y = m / MAPX;
    monster->npc.random_walk = 18 * 20;
    monster->npc.make_light = 1;

    copy_text(monster->npc.say_kill, "Yes! Die, %s!");
    copy_text(monster->npc.say_enemy, "Yahoo! An enemy! Prepare to die, %s!");
    copy_text(monster->npc.say_death, "Thank you %s! Everything is better than being here.");
    monster->npc.death_talk = 33;

    base = sbase * 5 + RANDOM(5);
    monster->npc_state.spawned_by = base;

    scale_to_base(monster, base);

    monster->points_tot = experience_of(monster);
    monster->gold = base * base + 1;
    monster->a_hp = 999999;
    monster->a_end = 999999;
    if (monster->skill[SK_MEDIT][ST_BARE] > 0) {
        monster->a_mana = 1000000;
    } else {
        monster->a_mana = RANDOM(4) * RANDOM(4) * RANDOM(4) * RANDOM(4) * RANDOM(4) * RANDOM(4) * 100;
    }

    monster->alignment = -RANDOM(7500);

    xlog("Created %s (%d) with base %d in Random Dungeon", monster->name, monster.nr(), base);

    equip_with_armor_and_weapon(monster);

    maybe_carry_loot(monster, base);

    monster.update();

    return miss;
}

int CrystalKind::use(Character c, Item it) const
{
    int cnt = 0;

    while (use_crystal_sub(it) > 4 && cnt < 4) {
        cnt++;
    }

    if (!cnt) {
        return 1;
    } else {
        return 0;
    }
}

static int prisoner_use(Character c, Item it)
{
    if (it->active) {
        return 0;
    }
    Character prisoner = Npc::spawn(PrisonerData(it).template_nr(), 0);
    if (!prisoner) {
        return 0;
    }

    if (!prisoner.place_near(it->x, it->y)) {
        prisoner.destroy_items();
        prisoner->used = USE_EMPTY;
        return 0;
    }

    prisoner->npc_state.spawned_by = c.nr();

    return 1;
}

/* a statuette that, used by whoever carries it, calls up a creature (its
   template; name: in "The <name> could not materialize.") to follow and guard
   them for 15 minutes; the statuette is used up */
static int call_statue(Character c, Item it, int creature, const char *name)
{
    if (!it->carried) {
        return 0;
    }

    Character monster = Character::create(creature, 1);
    if (!monster.place_near(c->x, c->y)) {
        monster->used = USE_EMPTY;
        c.log(0, "The %s could not materialize.\n", name);
        return 0;
    }

    c.release(it);
    it->used = USE_EMPTY;

    monster->any.group = 65536 + c.nr();      // set group
    monster->npc.help_group = 65536 + c.nr(); // protect all other members of this group

    monster->npc_state.master = c.nr();                    // obey and protect char
    monster->npc_state.follow_target = c.nr();             // follow char
    monster->npc.die_at = globals()->ticker + minutes(15); // self destruction

    return 1;
}

static int gargoyle_use(Character c, Item it)
{
    return call_statue(c, it, CT_STATUE_GARGOYLE, "Gargoyle");
}

static int grolm_use(Character c, Item it)
{
    return call_statue(c, it, CT_STATUE_GROLM, "Grolm");
}

namespace {

const SpawnKind spawn{};
const SkullKind skull{};
const GraveKind grave{};
const CrystalKind crystal{};
/* prisoner: creates an NPC (item_spawn.cpp) */
const UserKind prisoner{{.use_by = prisoner_use}};
/* statuette of Gargoyle */
const UserKind gargoyle{{.use_by = gargoyle_use}};
/* statuette of Grolm */
const UserKind grolm{{.use_by = grolm_use}};
} // namespace

const ItemKind &spawn_kind = spawn;
const ItemKind &skull_kind = skull;
const ItemKind &grave_kind = grave;
const ItemKind &crystal_kind = crystal;
const ItemKind &prisoner_kind = prisoner;
const ItemKind &gargoyle_kind = gargoyle;
const ItemKind &grolm_kind = grolm;
