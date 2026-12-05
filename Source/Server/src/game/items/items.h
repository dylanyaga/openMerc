/*
 * The item kinds (item_kind.h): one class per item driver, or per group of
 * drivers that behave the same. Their methods are defined in the
 * item_<area>.cpp files (the file is named with each kind); item_kind.cpp
 * maps the drivers to them.
 */
#ifndef OPENMERC_ITEMS_H
#define OPENMERC_ITEMS_H

#include "game/items/item_kind.h"

/* chests, flowers, the personal chest, the silver candle: hand out an item (item_create.cpp) */
class CreateItemKind : public UserKind {
  public:
    int use_by(Character c, Item it) const override;
};

/* doors, also invisible ones (item_doors.cpp) */
class DoorKind : public ItemKind {
  public:
    int use(Character c, Item it) const override;
};

/* lock pick (used on a door) (item_doors.cpp) */
class LockpickKind : public UserKind {
  public:
    int use_by(Character c, Item it) const override;
};

/* flasks and potions: mixing (item_potions.cpp) */
class PotionKind : public UserKind {
  public:
    int use_by(Character c, Item it) const override;
};

/* the stone with the sword (item_crafting.cpp) */
class StoneSwordKind : public UserKind {
  public:
    int use_by(Character c, Item it) const override;
};

/* portals, ladders, doors that move you (item_teleport.cpp) */
class TeleportKind : public UserKind {
  public:
    int use_by(Character c, Item it) const override;

  protected:
    int nobody(Item it) const override
    {
        return 1;
    }
};

/* tombstone holding a dead player's items (item_create.cpp) */
class TombKind : public UserKind {
  public:
    int use_by(Character c, Item it) const override;
};

/* a scroll that raises something of its reader's; it is used up when it
   does (item_magic.cpp) */
class RaiseScrollKind : public ItemKind {
  public:
    int use(Character c, Item it) const final;

  protected:
    /* raises it and tells c; false: it can't (c is told why) */
    virtual bool raise(Character c, Item it) const = 0;
};

/* raises a skill, or teaches it (item_magic.cpp) */
class SkillScrollKind final : public RaiseScrollKind {
  protected:
    bool raise(Character c, Item it) const override;
};

/* green crystal (item_spawn.cpp) */
class CrystalKind : public ItemKind {
  public:
    int use(Character c, Item it) const override;
};

/* raises an attribute by one (item_magic.cpp) */
class AttribScrollKind final : public RaiseScrollKind {
  protected:
    bool raise(Character c, Item it) const override;
};

/* raises a pool (hitpoints, endurance, mana) by the scroll's amount, paying
   its raise cost into the reader's experience (item_magic.cpp) */
class PoolScrollKind : public RaiseScrollKind {
  protected:
    bool raise(Character c, Item it) const final;
    /* the pool's name in the texts */
    virtual const char *pool_name() const = 0;
    /* its bare value, maximum and difficulty, and setting the bare value */
    virtual int bare(Character c) const = 0;
    virtual int maximum(Character c) const = 0;
    virtual int difficulty(Character c) const = 0;
    virtual void set_bare(Character c, int v) const = 0;
    /* what raising it from v costs (RaiseCost) */
    virtual int cost(int v, int difficulty) const = 0;
};

/* scroll of hitpoints (item_magic.cpp) */
class HpScrollKind final : public PoolScrollKind {
  protected:
    const char *pool_name() const override
    {
        return "Hitpoints";
    }
    int bare(Character c) const override;
    int maximum(Character c) const override;
    int difficulty(Character c) const override;
    void set_bare(Character c, int v) const override;
    int cost(int v, int difficulty) const override;
};

/* scroll of endurance (item_magic.cpp) */
class EndScrollKind final : public PoolScrollKind {
  protected:
    const char *pool_name() const override
    {
        return "Endurance";
    }
    int bare(Character c) const override;
    int maximum(Character c) const override;
    int difficulty(Character c) const override;
    void set_bare(Character c, int v) const override;
    int cost(int v, int difficulty) const override;
};

/* scroll of mana (item_magic.cpp) */
class ManaScrollKind final : public PoolScrollKind {
  protected:
    const char *pool_name() const override
    {
        return "Mana";
    }
    int bare(Character c) const override;
    int maximum(Character c) const override;
    int difficulty(Character c) const override;
    void set_bare(Character c, int v) const override;
    int cost(int v, int difficulty) const override;
};

/* leather necklace + lizard's teeth (item_crafting.cpp) */
class NecklaceKind : public UserKind {
  public:
    int use_by(Character c, Item it) const override;
};

/* portal into the labyrinth (item_teleport.cpp) */
class LabyrinthKind : public UserKind {
  public:
    int use_by(Character c, Item it) const override;
};

/* holes and ladders (item_teleport.cpp) */
class LadderKind : public UserKind {
  public:
    int use_by(Character c, Item it) const override;
};

/* ratling / greenling eye collector (item_crafting.cpp, item_look.cpp) */
class EyeCollectorKind : public UserKind {
  public:
    int use_by(Character c, Item it) const override;
    void look(Character c, Item it) const override;
};

/* a god's weapon: wielding it, one calls on the god. One who serves the god
   is protected (the weapon's spell) and gets a common weapon in its place;
   anyone else loses the weapon (item_magic.cpp) */
class GodWeaponKind : public ItemKind {
  public:
    int use(Character c, Item it) const final;

  protected:
    /* c serves this weapon's god */
    virtual bool serves(Character c) const = 0;
    /* to one who calls without wielding it */
    virtual const char *not_wielded() const = 0;
    /* to one who doesn't serve the god */
    virtual const char *how_dare() const = 0;
    /* to one who does */
    virtual const char *protected_by() const = 0;
};

/* Skua's weapons: not for the purple (item_magic.cpp) */
class SkuaWeaponKind final : public GodWeaponKind {
  protected:
    bool serves(Character c) const override;
    const char *not_wielded() const override
    {
        return "You cannot use Skua's weapon if you're not wielding it.\n";
    }
    const char *how_dare() const override
    {
        return "How dare you to call on Skua to help you? Slave of the Purple One!\n";
    }
    const char *protected_by() const override
    {
        return "You feel Skua's presence protect you.\n";
    }
};

/* levers (and a picture) (item_doors.cpp) */
class LeverKind : public ItemKind {
  public:
    int use(Character c, Item it) const override;
};

/* huge skull, golden candle: spawn NPCs (item_spawn.cpp) */
class SpawnKind : public ItemKind {
  public:
    int use(Character c, Item it) const override;
};

/* stone pile (item_create.cpp) */
class StonePileKind : public UserKind {
  public:
    int use_by(Character c, Item it) const override;
};

/* tavern scroll etc. (item_teleport.cpp) */
class TeleportScrollKind : public UserKind {
  public:
    int use_by(Character c, Item it) const override;

  protected:
    int nobody(Item it) const override
    {
        return 1;
    }
};

/* gold/silver ring and pieces: build a ring (item_crafting.cpp) */
class RingPartKind : public UserKind {
  public:
    int use_by(Character c, Item it) const override;
};

/* mine wall (item_mines.cpp) */
class MineWallKind : public UserKind {
  public:
    int use_by(Character c, Item it) const override;
};

/* mine wall, fast (item_mines.cpp) */
class FastMineWallKind : public UserKind {
  public:
    int use_by(Character c, Item it) const override;
};

/* skulls (mine respawn) (item_spawn.cpp) */
class SkullKind : public ItemKind {
  public:
    int use(Character c, Item it) const override;
};

/* a statuette that, used by whoever carries it, calls up a creature to
   follow and guard them for 15 minutes; the statuette is used up
   (item_spawn.cpp) */
class StatueKind : public UserKind {
  public:
    int use_by(Character c, Item it) const final;

  protected:
    /* the creature's template */
    virtual int creature() const = 0;
    /* its name, in "The <name> could not materialize." */
    virtual const char *creature_name() const = 0;
};

/* statuette of gargoyle (item_spawn.cpp) */
class GargoyleKind final : public StatueKind {
  protected:
    int creature() const override
    {
        return CT_STATUE_GARGOYLE;
    }
    const char *creature_name() const override
    {
        return "Gargoyle";
    }
};

/* grave (item_spawn.cpp) */
class GraveKind : public ItemKind {
  public:
    int use(Character c, Item it) const override;
};

/* water pot (item_create.cpp) */
class WaterPotKind : public UserKind {
  public:
    int use_by(Character c, Item it) const override;
};

/* part of an amulet (item_crafting.cpp) */
class AmuletPartKind : public UserKind {
  public:
    int use_by(Character c, Item it) const override;
};

/* pentagram (pentagram quest) (item_pentagram.cpp) */
class PentagramKind : public ItemKind {
  public:
    int use(Character c, Item it) const override;
};

/* the Seyan'du shrines (item_shrines.cpp) */
class SeyanShrineKind : public UserKind {
  public:
    int use_by(Character c, Item it) const override;
};

/* Seyan'du door (item_doors.cpp) */
class SeyanDoorKind : public DoorKind {
  public:
    int use(Character c, Item it) const override;
};

/* magic gate 1 in lab 13 (item_step.cpp) */
class Lab13Gate1Kind : public FloorKind {
  public:
    int step(Character c, Item it) const override;
};

/* traps (item_step.cpp) */
class TrapKind : public FloorKind {
  public:
    int step(Character c, Item it) const override;
    void step_off(Character c, Item it) const override;
};

/* magic gate 2 in lab 13, clan pentagram (item_step.cpp) */
class Lab13Gate2Kind : public FloorKind {
  public:
    int step(Character c, Item it) const override;
};

/* the Purple One's weapons: purple only (item_magic.cpp) */
class PurpleWeaponKind final : public GodWeaponKind {
  protected:
    bool serves(Character c) const override;
    const char *not_wielded() const override
    {
        return "You cannot use the Purple One's weapon if you're not wielding it.\n";
    }
    const char *how_dare() const override
    {
        return "How dare you to call on the Purple One to help you? Slave of Skua!\n";
    }
    const char *protected_by() const override
    {
        return "You feel the Purple One's presence protect you.\n";
    }
};

/* shrine (item_shrines.cpp) */
class ShrineKind : public UserKind {
  public:
    int use_by(Character c, Item it) const override;
};

/* treasure chests (item_create.cpp) */
class TreasureChestKind : public UserKind {
  public:
    int use_by(Character c, Item it) const override;
};

/* staff of kill undead (item_shrines.cpp) */
class KillUndeadKind : public UserKind {
  public:
    int use_by(Character c, Item it) const override;
};

/* Seyan'du portal (item_teleport.cpp) */
class SeyanPortalKind : public UserKind {
  public:
    int use_by(Character c, Item it) const override;
};

/* magic portals out of the labyrinth (item_teleport.cpp) */
class MagicPortalKind : public UserKind {
  public:
    int use_by(Character c, Item it) const override;

  protected:
    int nobody(Item it) const override
    {
        return 1;
    }
};

/* arena portal (item_step.cpp) */
class ArenaGateKind : public FloorKind {
  public:
    int step(Character c, Item it) const override;
};

/* bless of Skua etc.: cast a spell (item_look.cpp, item_magic.cpp) */
class SpellScrollKind : public UserKind {
  public:
    int use_by(Character c, Item it) const override;
    void look(Character c, Item it) const override;
};

/* Black Stronghold blood pentagram (item_pentagram.cpp) */
class BloodPentaKind : public UserKind {
  public:
    int use_by(Character c, Item it) const override;
    void expire(Item it) const override;
};

/* prisoner: creates an NPC (item_spawn.cpp) */
class PrisonerKind : public UserKind {
  public:
    int use_by(Character c, Item it) const override;
};

/* Black Stronghold coin parts (rotate) (item_doors.cpp) */
class CoinKind : public UserKind {
  public:
    int use_by(Character c, Item it) const override;
};

/* shrine of change (item_shrines.cpp) */
class ShrineOfChangeKind : public UserKind {
  public:
    int use_by(Character c, Item it) const override;
};

/* explorer points (item_teleport.cpp) */
class ExplorerPointKind : public UserKind {
  public:
    int use_by(Character c, Item it) const override;
    /* says when it's too early in the viewer's career for it (item_look.cpp) */
    void describe_more(Character viewer, Item it) const override;
};

/* statuette of Grolm (item_spawn.cpp) */
class GrolmKind final : public StatueKind {
  protected:
    int creature() const override
    {
        return CT_STATUE_GROLM;
    }
    const char *creature_name() const override
    {
        return "Grolm";
    }
};

/* treasure chest with gold (item_create.cpp) */
class GoldChestKind : public UserKind {
  public:
    int use_by(Character c, Item it) const override;
};

/* lab 8 key parts (item_crafting.cpp) */
class Lab8KeyKind : public UserKind {
  public:
    int use_by(Character c, Item it) const override;
};

/* floor trap portals (item_step.cpp); only stepped on: using one does
   nothing (it is highlighted as a hint) */
class FloorPortalKind : public FloorKind {
  public:
    int step(Character c, Item it) const override;
};

/* lab 8 shrines with gems (item_shrines.cpp) */
class Lab8ShrineKind : public UserKind {
  public:
    int use_by(Character c, Item it) const override;
};

/* lab 8 shrine for the portal (offer money) (item_shrines.cpp) */
class Lab8MoneyShrineKind : public UserKind {
  public:
    int use_by(Character c, Item it) const override;
};

/* lab 9 switches (lab9.cpp) */
class Lab9SwitchKind : public ItemKind {
  public:
    int use(Character c, Item it) const override;
};

/* the ice egg and ice cloak: they melt (their own wear texts) and, in a
   backpack, only every 4th tick; they have nothing to use, step on or look
   at (item_tick.cpp) */
class IceKind final : public ItemKind {
  public:
    const char *wear_message(int state) const override;
    bool ages_in_backpack(int clock) const override;
};

/* candles: using one lights it; the template does the rest (its light and
   lit sprite for its duration, then the ticker puts it out) (item_use.cpp) */
class CandleKind final : public UserKind {
  public:
    int use_by(Character c, Item it) const override;
};

/* lab 9 one-way doors (lab9.cpp) */
class Lab9DoorKind : public ItemKind {
  public:
    int use(Character c, Item it) const override;
};

/* trash can (item_create.cpp) */
class TrashCanKind : public UserKind {
  public:
    int use_by(Character c, Item it) const override;
};

/* soulstones (item_soulstone.cpp) */
class SoulstoneKind : public UserKind {
  public:
    int use_by(Character c, Item it) const override;
};

/* campfire: a fire floor (item_step.cpp) */
class CampfireKind : public FloorKind {
  public:
    int step(Character c, Item it) const override;
    void step_off(Character c, Item it) const override;
};

/* the pentagram tick (item_pentagram.cpp), run by ItemTicker::expire_row() */
void pentagram(int in);

/* a random "special" item made from template temp: a random prefix (Shining,
   Godly) and suffix (of the Lion, ...) add light or attribute bonuses
   (item_create.cpp; treasure chests) */
int create_special_item(int temp);

/* (from the old funcs.h) */
int sub_door_driver(Item door);

#endif
