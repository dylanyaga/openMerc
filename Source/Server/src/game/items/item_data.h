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
 * Views of the item drivers' data slots (struct item's data[]; the slot
 * names IDD_* are in Common/itemdrivers.h): one small class per driver group
 * with a getter and a setter per slot (TombData(it).body(),
 * TombData(it).set_body(v)), so a driver's state is read and written by
 * name in one place. Generated from itemdrivers.h's groups; a new slot
 * gets its IDD_ name there and its getter/setter here. Code outside the
 * views doesn't index data[] by IDD_ names (tests/bans.toml).
 */
#ifndef OPENMERC_ITEM_DATA_H
#define OPENMERC_ITEM_DATA_H

#include "core/entity/item.h"
#include "Common/itemdrivers.h"

/* IDR_DOOR, IDR_INVISDOOR (also hard-coded item 15220, the lab 13 doors) */
class DoorData {
  public:
    constexpr explicit DoorData(Item h) : h_(h)
    {}
    /* key template; 0 = no lock; DOOR_KEY_* below: no key opens it */
    unsigned int key() const
    {
        return h_->data[IDD_DOOR_KEY];
    }
    void set_key(unsigned int v) const
    {
        h_->data[IDD_DOOR_KEY] = v;
    }
    /* locked (set when closed with the key) */
    unsigned int locked() const
    {
        return h_->data[IDD_DOOR_LOCKED];
    }
    void set_locked(unsigned int v) const
    {
        h_->data[IDD_DOOR_LOCKED] = v;
    }
    /* lock-picking difficulty, 0 = can't be picked */
    unsigned int pickdiff() const
    {
        return h_->data[IDD_DOOR_PICKDIFF];
    }
    void set_pickdiff(unsigned int v) const
    {
        h_->data[IDD_DOOR_PICKDIFF] = v;
    }
    /* the key is used up */
    unsigned int keyvanish() const
    {
        return h_->data[IDD_DOOR_KEYVANISH];
    }
    void set_keyvanish(unsigned int v) const
    {
        h_->data[IDD_DOOR_KEYVANISH] = v;
    }

  private:
    Item h_;
};

/* IDR_LOCKPICK */
class LockpickData {
  public:
    constexpr explicit LockpickData(Item h) : h_(h)
    {}
    /* added to the lock-picking skill */
    unsigned int bonus() const
    {
        return h_->data[IDD_LOCKPICK_BONUS];
    }
    void set_bonus(unsigned int v) const
    {
        h_->data[IDD_LOCKPICK_BONUS] = v;
    }

  private:
    Item h_;
};

/* IDR_CREATEITEM, IDR_PERSONALCHEST, IDR_ATTACKTRIGGER */
class CreateData {
  public:
    constexpr explicit CreateData(Item h) : h_(h)
    {}
    /* item handed out */
    unsigned int template_nr() const
    {
        return h_->data[IDD_CREATE_TEMPLATE];
    }
    void set_template_nr(unsigned int v) const
    {
        h_->data[IDD_CREATE_TEMPLATE] = v;
    }
    /* IDR_PERSONALCHEST: bind the item to its taker */
    unsigned int personal() const
    {
        return h_->data[IDD_CREATE_PERSONAL];
    }
    void set_personal(unsigned int v) const
    {
        h_->data[IDD_CREATE_PERSONAL] = v;
    }

  private:
    Item h_;
};

/* IDR_PERSONAL */
class PersonalData {
  public:
    constexpr explicit PersonalData(Item h) : h_(h)
    {}
    /* owner (cn), 0 = not bound yet */
    unsigned int owner() const
    {
        return h_->data[IDD_PERSONAL_OWNER];
    }
    void set_owner(unsigned int v) const
    {
        h_->data[IDD_PERSONAL_OWNER] = v;
    }

  private:
    Item h_;
};

/* IDR_QUESTITEM */
class QuestItemData {
  public:
    constexpr explicit QuestItemData(Item h) : h_(h)
    {}
    /* the player it is for (cn) */
    int owner() const
    {
        return (int)h_->data[IDD_QUESTITEM_OWNER];
    }
    void set_owner(int v) const
    {
        h_->data[IDD_QUESTITEM_OWNER] = (unsigned int)v;
    }
    /* one of a quest, and for this player: any item may be asked */
    bool belongs_to(Character who) const
    {
        return h_.is_quest_item() && owner() == who.nr();
    }

  private:
    Item h_;
};

/* IDR_GOLDCHEST */
class GoldChestData {
  public:
    constexpr explicit GoldChestData(Item h) : h_(h)
    {}
    /* gold handed out */
    unsigned int amount() const
    {
        return h_->data[IDD_GOLDCHEST_AMOUNT];
    }
    void set_amount(unsigned int v) const
    {
        h_->data[IDD_GOLDCHEST_AMOUNT] = v;
    }

  private:
    Item h_;
};

/* IDR_WATERPOT */
class WaterPotData {
  public:
    constexpr explicit WaterPotData(Item h) : h_(h)
    {}
    /* item handed out */
    unsigned int template_nr() const
    {
        return h_->data[IDD_WATERPOT_TEMPLATE];
    }
    void set_template_nr(unsigned int v) const
    {
        h_->data[IDD_WATERPOT_TEMPLATE] = v;
    }
    /* item template needed in hand */
    unsigned int needs() const
    {
        return h_->data[IDD_WATERPOT_NEEDS];
    }
    void set_needs(unsigned int v) const
    {
        h_->data[IDD_WATERPOT_NEEDS] = v;
    }

  private:
    Item h_;
};

/* IDR_NECKLACE */
class NecklaceData {
  public:
    constexpr explicit NecklaceData(Item h) : h_(h)
    {}
    /* last template of the chain: full */
    unsigned int maxtemp() const
    {
        return h_->data[IDD_NECKLACE_MAXTEMP];
    }
    void set_maxtemp(unsigned int v) const
    {
        h_->data[IDD_NECKLACE_MAXTEMP] = v;
    }

  private:
    Item h_;
};

/* IDR_STONESWORD */
class StoneSwordData {
  public:
    constexpr explicit StoneSwordData(Item h) : h_(h)
    {}
    /* item handed out */
    unsigned int template_nr() const
    {
        return h_->data[IDD_STONESWORD_TEMPLATE];
    }
    void set_template_nr(unsigned int v) const
    {
        h_->data[IDD_STONESWORD_TEMPLATE] = v;
    }

  private:
    Item h_;
};

/* IDR_TELEPORT, IDR_TELEPORT3, IDR_SEYANPORTAL, IDR_FLOORPORTAL */
class TeleportData {
  public:
    constexpr explicit TeleportData(Item h) : h_(h)
    {}
    /* destination */
    unsigned int x() const
    {
        return h_->data[IDD_TELE_X];
    }
    void set_x(unsigned int v) const
    {
        h_->data[IDD_TELE_X] = v;
    }
    unsigned int y() const
    {
        return h_->data[IDD_TELE_Y];
    }
    void set_y(unsigned int v) const
    {
        h_->data[IDD_TELE_Y] = v;
    }
    /* IDR_TELEPORT: lab solved by taking it (0 = plain teleport) */
    unsigned int lab() const
    {
        return h_->data[IDD_TELE_LAB];
    }
    void set_lab(unsigned int v) const
    {
        h_->data[IDD_TELE_LAB] = v;
    }
    /* IDR_TELEPORT: experience for solving it */
    unsigned int labexp() const
    {
        return h_->data[IDD_TELE_LABEXP];
    }
    void set_labexp(unsigned int v) const
    {
        h_->data[IDD_TELE_LABEXP] = v;
    }

  private:
    Item h_;
};

/* IDR_TELEPORTSCROLL (also the lag scroll given at logout) */
class TeleScrollData {
  public:
    constexpr explicit TeleScrollData(Item h) : h_(h)
    {}
    /* destination */
    unsigned int x() const
    {
        return h_->data[IDD_TSCROLL_X];
    }
    void set_x(unsigned int v) const
    {
        h_->data[IDD_TSCROLL_X] = v;
    }
    unsigned int y() const
    {
        return h_->data[IDD_TSCROLL_Y];
    }
    void set_y(unsigned int v) const
    {
        h_->data[IDD_TSCROLL_Y] = v;
    }
    /* lag scroll: tick of the logout, 0 = plain scroll */
    unsigned int lagtime() const
    {
        return h_->data[IDD_TSCROLL_LAGTIME];
    }
    void set_lagtime(unsigned int v) const
    {
        h_->data[IDD_TSCROLL_LAGTIME] = v;
    }

  private:
    Item h_;
};

/* recall spell items (temp SK_RECALL) */
class RecallData {
  public:
    constexpr explicit RecallData(Item h) : h_(h)
    {}
    /* destination */
    unsigned int x() const
    {
        return h_->data[IDD_RECALL_X];
    }
    void set_x(unsigned int v) const
    {
        h_->data[IDD_RECALL_X] = v;
    }
    unsigned int y() const
    {
        return h_->data[IDD_RECALL_Y];
    }
    void set_y(unsigned int v) const
    {
        h_->data[IDD_RECALL_Y] = v;
    }

  private:
    Item h_;
};

/* IDR_LADDER */
class LadderData {
  public:
    constexpr explicit LadderData(Item h) : h_(h)
    {}
    /* destination relative to the ladder */
    unsigned int dx() const
    {
        return h_->data[IDD_LADDER_DX];
    }
    void set_dx(unsigned int v) const
    {
        h_->data[IDD_LADDER_DX] = v;
    }
    unsigned int dy() const
    {
        return h_->data[IDD_LADDER_DY];
    }
    void set_dy(unsigned int v) const
    {
        h_->data[IDD_LADDER_DY] = v;
    }

  private:
    Item h_;
};

/* IDR_TOMB */
class TombData {
  public:
    constexpr explicit TombData(Item h) : h_(h)
    {}
    /* the body (cn) whose items it holds */
    unsigned int body() const
    {
        return h_->data[IDD_TOMB_BODY];
    }
    void set_body(unsigned int v) const
    {
        h_->data[IDD_TOMB_BODY] = v;
    }

  private:
    Item h_;
};

/* IDR_SKILLSCROLL */
class ScrollData {
  public:
    constexpr explicit ScrollData(Item h) : h_(h)
    {}
    /* skill number */
    unsigned int skill() const
    {
        return h_->data[IDD_SCROLL_SKILL];
    }
    void set_skill(unsigned int v) const
    {
        h_->data[IDD_SCROLL_SKILL] = v;
    }
    /* only teaches the skill, can't raise it */
    unsigned int newonly() const
    {
        return h_->data[IDD_SCROLL_NEWONLY];
    }
    void set_newonly(unsigned int v) const
    {
        h_->data[IDD_SCROLL_NEWONLY] = v;
    }
    /* attribute number */
    unsigned int attrib() const
    {
        return h_->data[IDD_SCROLL_ATTRIB];
    }
    void set_attrib(unsigned int v) const
    {
        h_->data[IDD_SCROLL_ATTRIB] = v;
    }
    unsigned int amount() const
    {
        return h_->data[IDD_SCROLL_AMOUNT];
    }
    void set_amount(unsigned int v) const
    {
        h_->data[IDD_SCROLL_AMOUNT] = v;
    }

  private:
    Item h_;
};

/* IDR_CRYSTAL */
class CrystalData {
  public:
    constexpr explicit CrystalData(Item h) : h_(h)
    {}
    /* NPC group it keeps populated */
    unsigned int group() const
    {
        return h_->data[IDD_CRYSTAL_GROUP];
    }
    void set_group(unsigned int v) const
    {
        h_->data[IDD_CRYSTAL_GROUP] = v;
    }
    /* wanted number of NPCs */
    unsigned int count() const
    {
        return h_->data[IDD_CRYSTAL_COUNT];
    }
    void set_count(unsigned int v) const
    {
        h_->data[IDD_CRYSTAL_COUNT] = v;
    }

  private:
    Item h_;
};

/* IDR_SKULL */
class SkullData {
  public:
    constexpr explicit SkullData(Item h) : h_(h)
    {}
    /* NPC group */
    unsigned int group() const
    {
        return h_->data[IDD_SKULL_GROUP];
    }
    void set_group(unsigned int v) const
    {
        h_->data[IDD_SKULL_GROUP] = v;
    }
    /* character template spawned */
    unsigned int template_nr() const
    {
        return h_->data[IDD_SKULL_TEMPLATE];
    }
    void set_template_nr(unsigned int v) const
    {
        h_->data[IDD_SKULL_TEMPLATE] = v;
    }
    /* max number alive */
    unsigned int max() const
    {
        return h_->data[IDD_SKULL_MAX];
    }
    void set_max(unsigned int v) const
    {
        h_->data[IDD_SKULL_MAX] = v;
    }
    /* 3-9: positions of mine walls that must stand */
    unsigned int wall(int i) const
    {
        return h_->data[IDD_SKULL_WALL1ST + i];
    }
    void set_wall(int i, unsigned int v) const
    {
        h_->data[IDD_SKULL_WALL1ST + i] = v;
    }

  private:
    Item h_;
};

/* IDR_EYECOLLECTOR */
class EyeCollectorData {
  public:
    constexpr explicit EyeCollectorData(Item h) : h_(h)
    {}
    /* 0-8: eye templates still missing */
    unsigned int need(int i) const
    {
        return h_->data[IDD_EYES_NEED1ST + i];
    }
    void set_need(int i, unsigned int v) const
    {
        h_->data[IDD_EYES_NEED1ST + i] = v;
    }
    /* template of the finished item */
    unsigned int result() const
    {
        return h_->data[IDD_EYES_RESULT];
    }
    void set_result(unsigned int v) const
    {
        h_->data[IDD_EYES_RESULT] = v;
    }

  private:
    Item h_;
};

/* IDR_SKUAWEAPON, IDR_PURPLEWEAPON */
class WeaponData {
  public:
    constexpr explicit WeaponData(Item h) : h_(h)
    {}
    /* sprite of the protection spell, 0 = default */
    unsigned int spellsprite() const
    {
        return h_->data[IDD_WEAPON_SPELLSPRITE];
    }
    void set_spellsprite(unsigned int v) const
    {
        h_->data[IDD_WEAPON_SPELLSPRITE] = v;
    }
    /* spell template, 0 = default */
    unsigned int spelltemp() const
    {
        return h_->data[IDD_WEAPON_SPELLTEMP];
    }
    void set_spelltemp(unsigned int v) const
    {
        h_->data[IDD_WEAPON_SPELLTEMP] = v;
    }
    /* template of the common weapon it is replaced by */
    unsigned int replace() const
    {
        return h_->data[IDD_WEAPON_REPLACE];
    }
    void set_replace(unsigned int v) const
    {
        h_->data[IDD_WEAPON_REPLACE] = v;
    }

  private:
    Item h_;
};

/* IDR_LEVER */
class LeverData {
  public:
    constexpr explicit LeverData(Item h) : h_(h)
    {}
    /* position of the item it switches */
    unsigned int target() const
    {
        return h_->data[IDD_LEVER_TARGET];
    }
    void set_target(unsigned int v) const
    {
        h_->data[IDD_LEVER_TARGET] = v;
    }

  private:
    Item h_;
};

/* IDR_SPAWN */
class SpawnData {
  public:
    constexpr explicit SpawnData(Item h) : h_(h)
    {}
    /* item template needed in hand, 0 = none */
    unsigned int needs() const
    {
        return h_->data[IDD_SPAWN_NEEDS];
    }
    void set_needs(unsigned int v) const
    {
        h_->data[IDD_SPAWN_NEEDS] = v;
    }
    /* character template spawned */
    unsigned int template_nr() const
    {
        return h_->data[IDD_SPAWN_TEMPLATE];
    }
    void set_template_nr(unsigned int v) const
    {
        h_->data[IDD_SPAWN_TEMPLATE] = v;
    }

  private:
    Item h_;
};

/* IDR_STONEPILE */
class StonePileData {
  public:
    constexpr explicit StonePileData(Item h) : h_(h)
    {}
    /* what can be found */
    unsigned int level() const
    {
        return h_->data[IDD_PILE_LEVEL];
    }
    void set_level(unsigned int v) const
    {
        h_->data[IDD_PILE_LEVEL] = v;
    }

  private:
    Item h_;
};

/* IDR_SPIDERWEB, IDR_GREENBALL: the items that keep guards */
class NestData {
  public:
    constexpr explicit NestData(Item h) : h_(h)
    {}
    /* guards it keeps, 0 = the built-in 3 */
    unsigned int guards() const
    {
        return h_->data[IDD_NEST_GUARDS];
    }
    /* average seconds until a missing guard is made anew, 0 = the built-in pace */
    unsigned int seconds() const
    {
        return h_->data[IDD_NEST_SECONDS];
    }

  private:
    Item h_;
};

/* IDR_GRAVE */
class GraveData {
  public:
    constexpr explicit GraveData(Item h) : h_(h)
    {}
    /* the character it spawned last */
    unsigned int spawned() const
    {
        return h_->data[IDD_GRAVE_SPAWNED];
    }
    void set_spawned(unsigned int v) const
    {
        h_->data[IDD_GRAVE_SPAWNED] = v;
    }

  private:
    Item h_;
};

/* IDR_MINEWALL, IDR_MINEWALLFAST */
class MineWallData {
  public:
    constexpr explicit MineWallData(Item h) : h_(h)
    {}
    /* template it turns into when broken */
    unsigned int next() const
    {
        return h_->data[IDD_MINE_NEXT];
    }
    void set_next(unsigned int v) const
    {
        h_->data[IDD_MINE_NEXT] = v;
    }
    /* strength left */
    unsigned int hp() const
    {
        return h_->data[IDD_MINE_HP];
    }
    void set_hp(unsigned int v) const
    {
        h_->data[IDD_MINE_HP] = v;
    }
    /* returned to the miner (mine_state) */
    unsigned int state() const
    {
        return h_->data[IDD_MINE_STATE];
    }
    void set_state(unsigned int v) const
    {
        h_->data[IDD_MINE_STATE] = v;
    }
    /* rebuilt after 15 minutes */
    unsigned int rebuild() const
    {
        return h_->data[IDD_MINE_REBUILD];
    }
    void set_rebuild(unsigned int v) const
    {
        h_->data[IDD_MINE_REBUILD] = v;
    }

  private:
    Item h_;
};

/* IDR_SOULSTONE */
class SoulstoneData {
  public:
    constexpr explicit SoulstoneData(Item h) : h_(h)
    {}
    unsigned int rank() const
    {
        return h_->data[IDD_SOUL_RANK];
    }
    void set_rank(unsigned int v) const
    {
        h_->data[IDD_SOUL_RANK] = v;
    }
    /* experience it holds */
    unsigned int exp() const
    {
        return h_->data[IDD_SOUL_EXP];
    }
    void set_exp(unsigned int v) const
    {
        h_->data[IDD_SOUL_EXP] = v;
    }

  private:
    Item h_;
};

/* IDR_PENTAGRAM */
class PentagramData {
  public:
    constexpr explicit PentagramData(Item h) : h_(h)
    {}
    /* pentagram number */
    unsigned int number() const
    {
        return h_->data[IDD_PENTA_NUMBER];
    }
    void set_number(unsigned int v) const
    {
        h_->data[IDD_PENTA_NUMBER] = v;
    }
    /* who activated it (cn) */
    unsigned int activator() const
    {
        return h_->data[IDD_PENTA_ACTIVATOR];
    }
    void set_activator(unsigned int v) const
    {
        h_->data[IDD_PENTA_ACTIVATOR] = v;
    }
    /* difficulty level (picks the enemies) */
    unsigned int level() const
    {
        return h_->data[IDD_PENTA_LEVEL];
    }
    void set_level(unsigned int v) const
    {
        h_->data[IDD_PENTA_LEVEL] = v;
    }

  private:
    Item h_;
};

/* IDR_SEYANSHRINE */
class SeyanShrineData {
  public:
    constexpr explicit SeyanShrineData(Item h) : h_(h)
    {}
    /* its bit in seyan_shrines */
    unsigned int bit() const
    {
        return h_->data[IDD_SEYANSHRINE_BIT];
    }
    void set_bit(unsigned int v) const
    {
        h_->data[IDD_SEYANSHRINE_BIT] = v;
    }

  private:
    Item h_;
};

/* IDR_SEYANSWORD */
class SeyanSwordData {
  public:
    constexpr explicit SeyanSwordData(Item h) : h_(h)
    {}
    /* owner (cn), 0 = none */
    unsigned int owner() const
    {
        return h_->data[IDD_SEYANSWORD_OWNER];
    }
    void set_owner(unsigned int v) const
    {
        h_->data[IDD_SEYANSWORD_OWNER] = v;
    }

  private:
    Item h_;
};

/* IDR_SPELLSCROLL */
class SpellData {
  public:
    constexpr explicit SpellData(Item h) : h_(h)
    {}
    /* skill number of the spell */
    unsigned int spell() const
    {
        return h_->data[IDD_SPELL_SPELL];
    }
    void set_spell(unsigned int v) const
    {
        h_->data[IDD_SPELL_SPELL] = v;
    }
    unsigned int power() const
    {
        return h_->data[IDD_SPELL_POWER];
    }
    void set_power(unsigned int v) const
    {
        h_->data[IDD_SPELL_POWER] = v;
    }
    unsigned int charges() const
    {
        return h_->data[IDD_SPELL_CHARGES];
    }
    void set_charges(unsigned int v) const
    {
        h_->data[IDD_SPELL_CHARGES] = v;
    }

  private:
    Item h_;
};

/* IDR_BLOODPENTA */
class BloodPentagramData {
  public:
    constexpr explicit BloodPentagramData(Item h) : h_(h)
    {}
    /* animation step, 0 = inactive */
    unsigned int state() const
    {
        return h_->data[IDD_BLOODPENTA_STATE];
    }
    void set_state(unsigned int v) const
    {
        h_->data[IDD_BLOODPENTA_STATE] = v;
    }
    /* first sprite */
    unsigned int sprite() const
    {
        return h_->data[IDD_BLOODPENTA_SPRITE];
    }
    void set_sprite(unsigned int v) const
    {
        h_->data[IDD_BLOODPENTA_SPRITE] = v;
    }

  private:
    Item h_;
};

/* IDR_PRISONER */
class PrisonerData {
  public:
    constexpr explicit PrisonerData(Item h) : h_(h)
    {}
    /* character template created */
    unsigned int template_nr() const
    {
        return h_->data[IDD_PRISONER_TEMPLATE];
    }
    void set_template_nr(unsigned int v) const
    {
        h_->data[IDD_PRISONER_TEMPLATE] = v;
    }

  private:
    Item h_;
};

/* IDR_BSCOIN */
class CoinData {
  public:
    constexpr explicit CoinData(Item h) : h_(h)
    {}
    /* first sprite */
    unsigned int sprite() const
    {
        return h_->data[IDD_COIN_SPRITE];
    }
    void set_sprite(unsigned int v) const
    {
        h_->data[IDD_COIN_SPRITE] = v;
    }
    /* 0-3 */
    unsigned int rotation() const
    {
        return h_->data[IDD_COIN_ROTATION];
    }
    void set_rotation(unsigned int v) const
    {
        h_->data[IDD_COIN_ROTATION] = v;
    }

  private:
    Item h_;
};

/* IDR_LAB8KEY */
class Lab8KeyData {
  public:
    constexpr explicit Lab8KeyData(Item h) : h_(h)
    {}
    /* part template that fits */
    unsigned int fits1() const
    {
        return h_->data[IDD_L8KEY_FITS1];
    }
    void set_fits1(unsigned int v) const
    {
        h_->data[IDD_L8KEY_FITS1] = v;
    }
    /* template of the joined parts */
    unsigned int result1() const
    {
        return h_->data[IDD_L8KEY_RESULT1];
    }
    void set_result1(unsigned int v) const
    {
        h_->data[IDD_L8KEY_RESULT1] = v;
    }
    /* the other part that fits */
    unsigned int fits2() const
    {
        return h_->data[IDD_L8KEY_FITS2];
    }
    void set_fits2(unsigned int v) const
    {
        h_->data[IDD_L8KEY_FITS2] = v;
    }
    unsigned int result2() const
    {
        return h_->data[IDD_L8KEY_RESULT2];
    }
    void set_result2(unsigned int v) const
    {
        h_->data[IDD_L8KEY_RESULT2] = v;
    }

  private:
    Item h_;
};

/* IDR_LAB8SHRINE */
class Lab8ShrineData {
  public:
    constexpr explicit Lab8ShrineData(Item h) : h_(h)
    {}
    /* item template to offer */
    unsigned int offer() const
    {
        return h_->data[IDD_L8SHRINE_OFFER];
    }
    void set_offer(unsigned int v) const
    {
        h_->data[IDD_L8SHRINE_OFFER] = v;
    }
    /* item template given for it */
    unsigned int gift() const
    {
        return h_->data[IDD_L8SHRINE_GIFT];
    }
    void set_gift(unsigned int v) const
    {
        h_->data[IDD_L8SHRINE_GIFT] = v;
    }

  private:
    Item h_;
};

/* IDR_LAB8MONEYSHRINE */
class MoneyShrineData {
  public:
    constexpr explicit MoneyShrineData(Item h) : h_(h)
    {}
    unsigned int price() const
    {
        return h_->data[IDD_MONEYSHRINE_PRICE];
    }
    void set_price(unsigned int v) const
    {
        h_->data[IDD_MONEYSHRINE_PRICE] = v;
    }
    /* destination */
    unsigned int x() const
    {
        return h_->data[IDD_MONEYSHRINE_X];
    }
    void set_x(unsigned int v) const
    {
        h_->data[IDD_MONEYSHRINE_X] = v;
    }
    unsigned int y() const
    {
        return h_->data[IDD_MONEYSHRINE_Y];
    }
    void set_y(unsigned int v) const
    {
        h_->data[IDD_MONEYSHRINE_Y] = v;
    }

  private:
    Item h_;
};

/* IDR_LAB9SWITCH */
class Lab9SwitchData {
  public:
    constexpr explicit Lab9SwitchData(Item h) : h_(h)
    {}
    /* switch bank number (1-) */
    unsigned int bank() const
    {
        return h_->data[IDD_LAB9SWITCH_BANK];
    }
    void set_bank(unsigned int v) const
    {
        h_->data[IDD_LAB9SWITCH_BANK] = v;
    }
    unsigned int state() const
    {
        return h_->data[IDD_LAB9SWITCH_STATE];
    }
    void set_state(unsigned int v) const
    {
        h_->data[IDD_LAB9SWITCH_STATE] = v;
    }

  private:
    Item h_;
};

/* IDR_LAB9DOOR */
class Lab9DoorData {
  public:
    constexpr explicit Lab9DoorData(Item h) : h_(h)
    {}
    unsigned int closed() const
    {
        return h_->data[IDD_LAB9DOOR_CLOSED];
    }
    void set_closed(unsigned int v) const
    {
        h_->data[IDD_LAB9DOOR_CLOSED] = v;
    }
    /* switch bank that opens it */
    unsigned int bank() const
    {
        return h_->data[IDD_LAB9DOOR_BANK];
    }
    void set_bank(unsigned int v) const
    {
        h_->data[IDD_LAB9DOOR_BANK] = v;
    }

  private:
    Item h_;
};

/* IDR_EXPLORERPOINT */
class ExploreData {
  public:
    constexpr explicit ExploreData(Item h) : h_(h)
    {}
    /* 0-3: bits set in explored..+3 */
    unsigned int flags(int i) const
    {
        return h_->data[IDD_EXPLORE_FLAGS1ST + i];
    }
    void set_flags(int i, unsigned int v) const
    {
        h_->data[IDD_EXPLORE_FLAGS1ST + i] = v;
    }
    /* experience (average) */
    unsigned int exp() const
    {
        return h_->data[IDD_EXPLORE_EXP];
    }
    void set_exp(unsigned int v) const
    {
        h_->data[IDD_EXPLORE_EXP] = v;
    }

  private:
    Item h_;
};

/* IDR_GREENBALL */
class GreenBallData {
  public:
    constexpr explicit GreenBallData(Item h) : h_(h)
    {}
    /* greenling spawned: template CT_GREENLING1ST + this */
    unsigned int kind() const
    {
        return h_->data[IDD_GREENBALL_KIND];
    }
    void set_kind(unsigned int v) const
    {
        h_->data[IDD_GREENBALL_KIND] = v;
    }

  private:
    Item h_;
};

/* IDR_HOLYWATER */
class HolyWaterData {
  public:
    constexpr explicit HolyWaterData(Item h) : h_(h)
    {}
    /* damage to undead */
    unsigned int damage() const
    {
        return h_->data[IDD_HOLYWATER_DAMAGE];
    }
    void set_damage(unsigned int v) const
    {
        h_->data[IDD_HOLYWATER_DAMAGE] = v;
    }

  private:
    Item h_;
};

/* IDR_TRAP */
class TrapData {
  public:
    constexpr explicit TrapData(Item h) : h_(h)
    {}
    /* 0 = arrow, ... (start_trap) */
    unsigned int type() const
    {
        return h_->data[IDD_TRAP_TYPE];
    }
    void set_type(unsigned int v) const
    {
        h_->data[IDD_TRAP_TYPE] = v;
    }
    /* position of the item it triggers, 0 = itself */
    unsigned int link() const
    {
        return h_->data[IDD_TRAP_LINK];
    }
    void set_link(unsigned int v) const
    {
        h_->data[IDD_TRAP_LINK] = v;
    }

  private:
    Item h_;
};

/* IDR_ARENAGATE */
class ArenaData {
  public:
    constexpr explicit ArenaData(Item h) : h_(h)
    {}
    /* position where the monster appears */
    unsigned int spawn() const
    {
        return h_->data[IDD_ARENA_SPAWN];
    }
    void set_spawn(unsigned int v) const
    {
        h_->data[IDD_ARENA_SPAWN] = v;
    }
    /* arena area: top left position */
    unsigned int from() const
    {
        return h_->data[IDD_ARENA_FROM];
    }
    void set_from(unsigned int v) const
    {
        h_->data[IDD_ARENA_FROM] = v;
    }
    /* bottom right */
    unsigned int to() const
    {
        return h_->data[IDD_ARENA_TO];
    }
    void set_to(unsigned int v) const
    {
        h_->data[IDD_ARENA_TO] = v;
    }

  private:
    Item h_;
};

/* any item with IF_HIDDEN */
class HiddenData {
  public:
    constexpr explicit HiddenData(Item h) : h_(h)
    {}
    /* added to the search difficulty */
    unsigned int difficulty() const
    {
        return h_->data[IDD_HIDDEN_DIFFICULTY];
    }
    void set_difficulty(unsigned int v) const
    {
        h_->data[IDD_HIDDEN_DIFFICULTY] = v;
    }

  private:
    Item h_;
};
#endif
