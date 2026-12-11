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
#include "core/raise_cost.h"
#include "app/game_log.h"
#include "game/effects/effect_kind.h"

namespace {

/* huge skull, golden candle: spawn NPCs (item_spawn.cpp) */
class SpawnKind final : public ItemKind {
  public:
    int use(Character c, Item it) const override;
};

} // namespace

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
        if (Character(n)->used == USE_ACTIVE && !Character(n).is_body() && Character(n).data(CHD_GROUP) == group) {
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
    if (Character(cc).data(0) == it.nr() && !Character(cc).is_body() && Character(cc)->used) {
        return 1;
    }

    cc = Npc::spawn(CT_UNDEAD, 0).nr();
    if (!Character(cc).place_near(it->x, it->y)) {
        Character(cc).destroy_items();
        Character(cc)->used = USE_EMPTY;
        return 1;
    }

    // create link between item and character
    Character(cc).set_data(0, it.nr());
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

static int use_crystal_sub(Item it)
{
    int group, n, cnt, base, pts = 0, m, z, tmp, sbase, miss = 0;
    static int temps[6] = {CT_MERCENARY_M, CT_HARAKIM_M,     CT_MERCENARY_F,
                           CT_HARAKIM_F,   CT_SKELETON_RACE, CT_GHOST_RACE}; // (sic: not templars)
    int baseg[20] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};

    group = CrystalData(it).group();

    for (n = 1, cnt = 0; n < MAXCHARS; n++) {
        if (Character(n)->used == USE_ACTIVE && !Character(n).is_body() && Character(n)->data[CHD_GROUP] == group) {
            base = Character(n)->data[0];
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

    tmp = temps[RANDOM(6)];

    Character monster = Character::create(tmp, 0);
    if (!monster.place_near(it->x, it->y)) {
        xlog("use_crystal (%d,%d): drop_char failed", it->x, it->y);
        monster->used = USE_EMPTY;
        return 0;
    }

    monster->data[CHD_GROUP] = group;

    do {
        m = RANDOM(64) + 128 + (RANDOM(64) + 64) * MAPX;
    } while (!Tile(m).can_enter());

    monster->goto_x = m % MAPX;
    monster->goto_y = m / MAPX;
    monster->data[NPD_RANDWALK] = 18 * 20;
    monster->data[NPD_MAKELIGHT] = 1;

    copy_text(monster->text[0], "Yes! Die, %s!");
    copy_text(monster->text[1], "Yahoo! An enemy! Prepare to die, %s!");
    copy_text(monster->text[3], "Thank you %s! Everything is better than being here.");
    monster->data[NPD_DEATHTALK] = 33;

    base = sbase * 5 + RANDOM(5);
    monster->data[0] = base;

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

    monster->points_tot = pts;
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

    if (monster->attrib[AT_AGIL][ST_BARE] >= 90 && monster->attrib[AT_STREN][ST_BARE] >= 90) // titanium
    {
        tmp = monster->worn[WN_HEAD] = Item::create_for(IT_TITANIUM_HELMET, monster).nr();
        Item(tmp)->carried = monster.nr();
        tmp = monster->worn[WN_BODY] = Item::create_for(IT_TITANIUM_ARMOR, monster).nr();
        Item(tmp)->carried = monster.nr();
        tmp = monster->worn[WN_ARMS] = Item::create_for(IT_TITANIUM_SLEEVES, monster).nr();
        Item(tmp)->carried = monster.nr();
        tmp = monster->worn[WN_LEGS] = Item::create_for(IT_TITANIUM_LEGGINGS, monster).nr();
        Item(tmp)->carried = monster.nr();
        tmp = monster->worn[WN_FEET] = Item::create_for(IT_TITANIUM_BOOTS, monster).nr();
        Item(tmp)->carried = monster.nr();
        tmp = monster->worn[WN_CLOAK] = Item::create_for(IT_TITANIUM_CLOAK, monster).nr();
        Item(tmp)->carried = monster.nr();
    } else if (monster->attrib[AT_AGIL][ST_BARE] >= 72 && monster->attrib[AT_STREN][ST_BARE] >= 72) //crystal
    {
        tmp = monster->worn[WN_HEAD] = Item::create_for(IT_CRYSTAL_HELMET, monster).nr();
        Item(tmp)->carried = monster.nr();
        tmp = monster->worn[WN_BODY] = Item::create_for(IT_CRYSTAL_ARMOR, monster).nr();
        Item(tmp)->carried = monster.nr();
        tmp = monster->worn[WN_ARMS] = Item::create_for(IT_CRYSTAL_SLEEVES, monster).nr();
        Item(tmp)->carried = monster.nr();
        tmp = monster->worn[WN_LEGS] = Item::create_for(IT_CRYSTAL_LEGGINGS, monster).nr();
        Item(tmp)->carried = monster.nr();
        tmp = monster->worn[WN_FEET] = Item::create_for(IT_CRYSTAL_BOOTS, monster).nr();
        Item(tmp)->carried = monster.nr();
        tmp = monster->worn[WN_CLOAK] = Item::create_for(IT_CRYSTAL_CLOAK, monster).nr();
        Item(tmp)->carried = monster.nr();
    } else if (monster->attrib[AT_AGIL][ST_BARE] >= 40 && monster->attrib[AT_STREN][ST_BARE] >= 40) //gold
    {
        tmp = monster->worn[WN_HEAD] = Item::create_for(IT_GOLDEN_HELMET, monster).nr();
        Item(tmp)->carried = monster.nr();
        tmp = monster->worn[WN_BODY] = Item::create_for(IT_GOLDEN_ARMOR, monster).nr();
        Item(tmp)->carried = monster.nr();
        tmp = monster->worn[WN_ARMS] = Item::create_for(IT_GOLDEN_SLEEVES, monster).nr();
        Item(tmp)->carried = monster.nr();
        tmp = monster->worn[WN_LEGS] = Item::create_for(IT_GOLDEN_LEGGINGS, monster).nr();
        Item(tmp)->carried = monster.nr();
        tmp = monster->worn[WN_FEET] = Item::create_for(IT_GOLDEN_BOOTS, monster).nr();
        Item(tmp)->carried = monster.nr();
        tmp = monster->worn[WN_CLOAK] = Item::create_for(IT_GOLDEN_CLOAK, monster).nr();
        Item(tmp)->carried = monster.nr();
    } else if (monster->attrib[AT_AGIL][ST_BARE] >= 24 && monster->attrib[AT_STREN][ST_BARE] >= 24) //steel
    {
        tmp = monster->worn[WN_HEAD] = Item::create_for(IT_STEEL_HELMET, monster).nr();
        Item(tmp)->carried = monster.nr();
        tmp = monster->worn[WN_BODY] = Item::create_for(IT_STEEL_ARMOR, monster).nr();
        Item(tmp)->carried = monster.nr();
        tmp = monster->worn[WN_ARMS] = Item::create_for(IT_STEEL_SLEEVES, monster).nr();
        Item(tmp)->carried = monster.nr();
        tmp = monster->worn[WN_LEGS] = Item::create_for(IT_STEEL_LEGGINGS, monster).nr();
        Item(tmp)->carried = monster.nr();
        tmp = monster->worn[WN_FEET] = Item::create_for(IT_STEEL_BOOTS, monster).nr();
        Item(tmp)->carried = monster.nr();
        tmp = monster->worn[WN_CLOAK] = Item::create_for(IT_STEEL_CLOAK, monster).nr();
        Item(tmp)->carried = monster.nr();
    } else if (monster->attrib[AT_AGIL][ST_BARE] >= 16 && monster->attrib[AT_STREN][ST_BARE] >= 16) //bronze
    {
        tmp = monster->worn[WN_HEAD] = Item::create_for(IT_BRONZE_HELMET, monster).nr();
        Item(tmp)->carried = monster.nr();
        tmp = monster->worn[WN_BODY] = Item::create_for(IT_BRONZE_ARMOR, monster).nr();
        Item(tmp)->carried = monster.nr();
        tmp = monster->worn[WN_ARMS] = Item::create_for(IT_BRONZE_SLEEVES, monster).nr();
        Item(tmp)->carried = monster.nr();
        tmp = monster->worn[WN_LEGS] = Item::create_for(IT_BRONZE_LEGGINGS, monster).nr();
        Item(tmp)->carried = monster.nr();
        tmp = monster->worn[WN_FEET] = Item::create_for(IT_BRONZE_BOOTS, monster).nr();
        Item(tmp)->carried = monster.nr();
        tmp = monster->worn[WN_CLOAK] = Item::create_for(IT_BRONZE_CLOAK, monster).nr();
        Item(tmp)->carried = monster.nr();
    } else if (monster->attrib[AT_AGIL][ST_BARE] >= 12 && monster->attrib[AT_STREN][ST_BARE] >= 12) //leather
    {
        tmp = monster->worn[WN_HEAD] = Item::create_for(IT_LEATHER_HELMET, monster).nr();
        Item(tmp)->carried = monster.nr();
        tmp = monster->worn[WN_BODY] = Item::create_for(IT_LEATHER_ARMOR, monster).nr();
        Item(tmp)->carried = monster.nr();
        tmp = monster->worn[WN_ARMS] = Item::create_for(IT_LEATHER_SLEEVES, monster).nr();
        Item(tmp)->carried = monster.nr();
        tmp = monster->worn[WN_LEGS] = Item::create_for(IT_LEATHER_LEGGINGS, monster).nr();
        Item(tmp)->carried = monster.nr();
        tmp = monster->worn[WN_FEET] = Item::create_for(IT_LEATHER_BOOTS, monster).nr();
        Item(tmp)->carried = monster.nr();
        tmp = monster->worn[WN_CLOAK] = Item::create_for(IT_LEATHER_CLOAK, monster).nr();
        Item(tmp)->carried = monster.nr();
    } else if (monster->attrib[AT_AGIL][ST_BARE] >= 10 && monster->attrib[AT_STREN][ST_BARE] >= 10) //cloth
    {
        tmp = monster->worn[WN_HEAD] = Item::create_for(IT_CLOTH_HELMET, monster).nr();
        Item(tmp)->carried = monster.nr();
        tmp = monster->worn[WN_BODY] = Item::create_for(IT_CLOTH_ARMOR, monster).nr();
        Item(tmp)->carried = monster.nr();
        tmp = monster->worn[WN_ARMS] = Item::create_for(IT_CLOTH_SLEEVES, monster).nr();
        Item(tmp)->carried = monster.nr();
        tmp = monster->worn[WN_LEGS] = Item::create_for(IT_CLOTH_LEGGINGS, monster).nr();
        Item(tmp)->carried = monster.nr();
        tmp = monster->worn[WN_FEET] = Item::create_for(IT_CLOTH_BOOTS, monster).nr();
        Item(tmp)->carried = monster.nr();
        tmp = monster->worn[WN_CLOAK] = Item::create_for(IT_CLOTH_CLOAK, monster).nr();
        Item(tmp)->carried = monster.nr();
    }

    if (monster->skill[SK_TWOHAND][ST_BARE] >= 60 && monster->attrib[AT_AGIL][ST_BARE] >= 50 &&
        monster->attrib[AT_STREN][ST_BARE] >= 75) {
        tmp = monster->worn[WN_RHAND] = Item::create_for(IT_TITANIUM_TWOHANDER, monster).nr();
        Item(tmp)->carried = monster.nr();
    } else if (monster->skill[SK_TWOHAND][ST_BARE] >= 45 && monster->attrib[AT_AGIL][ST_BARE] >= 40 &&
               monster->attrib[AT_STREN][ST_BARE] >= 60) {
        tmp = monster->worn[WN_RHAND] = Item::create_for(IT_CRYSTAL_TWOHANDER, monster).nr();
        Item(tmp)->carried = monster.nr();
    } else if (monster->skill[SK_TWOHAND][ST_BARE] >= 30 && monster->attrib[AT_AGIL][ST_BARE] >= 30 &&
               monster->attrib[AT_STREN][ST_BARE] >= 40) {
        tmp = monster->worn[WN_RHAND] = Item::create_for(IT_GOLDEN_TWOHANDER, monster).nr();
        Item(tmp)->carried = monster.nr();
    } else if (monster->skill[SK_TWOHAND][ST_BARE] >= 15 && monster->attrib[AT_AGIL][ST_BARE] >= 20 &&
               monster->attrib[AT_STREN][ST_BARE] >= 24) {
        tmp = monster->worn[WN_RHAND] = Item::create_for(IT_STEEL_TWOHANDER, monster).nr();
        Item(tmp)->carried = monster.nr();
    } else if (monster->skill[SK_TWOHAND][ST_BARE] >= 1 && monster->attrib[AT_AGIL][ST_BARE] >= 10 &&
               monster->attrib[AT_STREN][ST_BARE] >= 12) {
        tmp = monster->worn[WN_RHAND] = Item::create_for(IT_BRONZE_TWOHANDER, monster).nr();
        Item(tmp)->carried = monster.nr();
    } else if (monster->skill[SK_SWORD][ST_BARE] >= 60 && monster->attrib[AT_AGIL][ST_BARE] >= 32 &&
               monster->attrib[AT_STREN][ST_BARE] >= 56) {
        tmp = monster->worn[WN_RHAND] = Item::create_for(IT_TITANIUM_SWORD, monster).nr();
        Item(tmp)->carried = monster.nr();
    } else if (monster->skill[SK_SWORD][ST_BARE] >= 45 && monster->attrib[AT_AGIL][ST_BARE] >= 24 &&
               monster->attrib[AT_STREN][ST_BARE] >= 48) {
        tmp = monster->worn[WN_RHAND] = Item::create_for(IT_CRYSTAL_SWORD, monster).nr();
        Item(tmp)->carried = monster.nr();
    } else if (monster->skill[SK_SWORD][ST_BARE] >= 30 && monster->attrib[AT_AGIL][ST_BARE] >= 16 &&
               monster->attrib[AT_STREN][ST_BARE] >= 32) {
        tmp = monster->worn[WN_RHAND] = Item::create_for(IT_GOLDEN_SWORD, monster).nr();
        Item(tmp)->carried = monster.nr();
    } else if (monster->skill[SK_SWORD][ST_BARE] >= 15 && monster->attrib[AT_AGIL][ST_BARE] >= 12 &&
               monster->attrib[AT_STREN][ST_BARE] >= 16) {
        tmp = monster->worn[WN_RHAND] = Item::create_for(IT_STEEL_SWORD, monster).nr();
        Item(tmp)->carried = monster.nr();
    } else if (monster->skill[SK_SWORD][ST_BARE] >= 1 && monster->attrib[AT_AGIL][ST_BARE] >= 8 &&
               monster->attrib[AT_STREN][ST_BARE] >= 8) {
        tmp = monster->worn[WN_RHAND] = Item::create_for(IT_BRONZE_SWORD, monster).nr();
        Item(tmp)->carried = monster.nr();
    } else if (monster->skill[SK_DAGGER][ST_BARE] >= 60 && monster->attrib[AT_AGIL][ST_BARE] >= 30 &&
               monster->attrib[AT_STREN][ST_BARE] >= 18) {
        tmp = monster->worn[WN_RHAND] = Item::create_for(IT_TITANIUM_DAGGER, monster).nr();
        Item(tmp)->carried = monster.nr();
    } else if (monster->skill[SK_DAGGER][ST_BARE] >= 45 && monster->attrib[AT_AGIL][ST_BARE] >= 24 &&
               monster->attrib[AT_STREN][ST_BARE] >= 14) {
        tmp = monster->worn[WN_RHAND] = Item::create_for(IT_CRYSTAL_DAGGER, monster).nr();
        Item(tmp)->carried = monster.nr();
    } else if (monster->skill[SK_DAGGER][ST_BARE] >= 30 && monster->attrib[AT_AGIL][ST_BARE] >= 16 &&
               monster->attrib[AT_STREN][ST_BARE] >= 10) {
        tmp = monster->worn[WN_RHAND] = Item::create_for(IT_GOLDEN_DAGGER, monster).nr();
        Item(tmp)->carried = monster.nr();
    } else if (monster->skill[SK_DAGGER][ST_BARE] >= 15 && monster->attrib[AT_AGIL][ST_BARE] >= 12 &&
               monster->attrib[AT_STREN][ST_BARE] >= 8) {
        tmp = monster->worn[WN_RHAND] = Item::create_for(IT_STEEL_DAGGER, monster).nr();
        Item(tmp)->carried = monster.nr();
    } else if (monster->skill[SK_DAGGER][ST_BARE] >= 1 && monster->attrib[AT_AGIL][ST_BARE] >= 1 &&
               monster->attrib[AT_STREN][ST_BARE] >= 1) {
        tmp = monster->worn[WN_RHAND] = Item::create_for(IT_BRONZE_DAGGER, monster).nr();
        Item(tmp)->carried = monster.nr();
    }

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

    prisoner.set_data(0, c.nr());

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

    monster.set_data(CHD_GROUP, 65536 + c.nr());     // set group
    monster.set_data(NPD_HELPGROUP, 65536 + c.nr()); // protect all other members of this group

    monster.set_data(CHD_MASTER, c.nr());                         // obey and protect char
    monster.set_data(NPD_FOLLOW, c.nr());                         // follow char
    monster.set_data(NPD_DIEAT, globals()->ticker + minutes(15)); // self destruction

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
