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
 * The item kinds (game/items/kinds/item_kind.h): the two families several
 * files use, and every kind's object, for the table in item_kind.cpp.
 *
 * Adding one: its object in the file of its theme (a UserKind or FloorKind
 * built from its functions, or a class of its own if it needs one), declared
 * here, and its driver's row in item_kind.cpp.
 */
#ifndef OPENMERC_ITEMS_KINDS_KINDS_H
#define OPENMERC_ITEMS_KINDS_KINDS_H

#include "core/entity.h"
#include "game/items/kinds/item_kind.h"

/* a kind that needs someone to use it: use() with no one answers nobody,
   else it is use_by */
class UserKind final : public ItemKind {
  public:
    struct Parts {
        int (*use_by)(Character c, Item it);
        int nobody = 0;
        void (*expire)(Item it) = nullptr;
        void (*look)(Character c, Item it) = nullptr;
        void (*describe_more)(Character viewer, Item it) = nullptr;
    };
    constexpr explicit UserKind(const Parts &p) : p_(p)
    {}
    bool needs_user() const override
    {
        return true;
    }
    int use(Character c, Item it) const override;
    void expire(Item it) const override;
    void look(Character c, Item it) const override;
    void describe_more(Character viewer, Item it) const override;

  private:
    Parts p_;
};

/* a kind that is stepped on (using it does nothing); stepping off does nothing
   unless step_off is given */
class FloorKind final : public ItemKind {
  public:
    struct Parts {
        int (*step)(Character c, Item it);
        void (*step_off)(Character c, Item it) = nullptr;
    };
    constexpr explicit FloorKind(const Parts &p) : p_(p)
    {}
    int use(Character c, Item it) const override;
    int step(Character c, Item it) const override;
    void step_off(Character c, Item it) const override;

  private:
    Parts p_;
};

/* what UserKinds share: made is given to c (false: no room, c is told) */
bool hand_over(Character c, Item it, Item made, const char *full);
/* 1: item in is a scroll that doesn't go into the labyrinth */
bool is_nolab_item(Item it);

extern const ItemKind &amulet_part_kind;
extern const ItemKind &arena_gate_kind;
extern const ItemKind &attrib_scroll_kind;
extern const ItemKind &blood_penta_kind;
extern const ItemKind &campfire_kind;
extern const ItemKind &candle_kind;
extern const ItemKind &coin_kind;
extern const ItemKind &create_item_kind;
extern const ItemKind &crystal_kind;
extern const ItemKind &door_kind;
extern const ItemKind &end_scroll_kind;
extern const ItemKind &explorer_point_kind;
extern const ItemKind &eye_collector_kind;
extern const ItemKind &fast_mine_wall_kind;
extern const ItemKind &floor_portal_kind;
extern const ItemKind &gargoyle_kind;
extern const ItemKind &gold_chest_kind;
extern const ItemKind &grave_kind;
extern const ItemKind &grolm_kind;
extern const ItemKind &hp_scroll_kind;
extern const ItemKind &ice_kind;
extern const ItemKind &inert_kind;
extern const ItemKind &kill_undead_kind;
extern const ItemKind &lab13_gate1_kind;
extern const ItemKind &lab13_gate2_kind;
extern const ItemKind &lab8_key_kind;
extern const ItemKind &lab8_money_shrine_kind;
extern const ItemKind &lab8_shrine_kind;
extern const ItemKind &lab9_door_kind;
extern const ItemKind &lab9_switch_kind;
extern const ItemKind &labyrinth_kind;
extern const ItemKind &ladder_kind;
extern const ItemKind &lever_kind;
extern const ItemKind &lockpick_kind;
extern const ItemKind &magic_portal_kind;
extern const ItemKind &mana_scroll_kind;
extern const ItemKind &mine_wall_kind;
extern const ItemKind &necklace_kind;
extern const ItemKind &pentagram_kind;
extern const ItemKind &potion_kind;
extern const ItemKind &prisoner_kind;
extern const ItemKind &purple_weapon_kind;
extern const ItemKind &ring_part_kind;
extern const ItemKind &seyan_door_kind;
extern const ItemKind &seyan_portal_kind;
extern const ItemKind &seyan_shrine_kind;
extern const ItemKind &shrine_kind;
extern const ItemKind &shrine_of_change_kind;
extern const ItemKind &skill_scroll_kind;
extern const ItemKind &skua_weapon_kind;
extern const ItemKind &skull_kind;
extern const ItemKind &soulstone_kind;
extern const ItemKind &spawn_kind;
extern const ItemKind &spell_scroll_kind;
extern const ItemKind &stone_pile_kind;
extern const ItemKind &stone_sword_kind;
extern const ItemKind &teleport_kind;
extern const ItemKind &teleport_scroll_kind;
extern const ItemKind &tomb_kind;
extern const ItemKind &trap_kind;
extern const ItemKind &trash_can_kind;
extern const ItemKind &treasure_chest_kind;
extern const ItemKind &water_pot_kind;

#endif
