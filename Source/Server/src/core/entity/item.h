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
 * Item: a handle on an item record (game_world().items, struct item in data.h).
 * See core/entity.h.
 */
#ifndef OPENMERC_ENTITY_ITEM_H
#define OPENMERC_ENTITY_ITEM_H

#include "core/data.h"
#include "core/entity/ids.h"
#include "core/entity/handle.h"
#include "core/entity/character.h"
#include "core/entity/char_template.h"
#include "core/entity/item_template.h"

class Item : public Handle<Item, ItemId, struct item> {
  public:
    using Handle::Handle;
    static auto &table()
    {
        return game_world().items;
    }
    /* every item in use (used != USE_EMPTY), from 1 in index order */
    static UsedRange<Item, MAXITEM> all()
    {
        return {};
    }

    bool has(unsigned long long flag) const
    {
        return (rec().flags & flag) != 0;
    }
    int driver() const
    {
        return rec().driver;
    }
    unsigned int data(int slot) const
    {
        return rec().data[slot];
    } /* itemdrivers.h IDD_ names */
    void set_data(int slot, unsigned int v) const
    {
        rec().data[slot] = v;
    }
    Character carried() const
    {
        return Character((int)rec().carried);
    }
    ItemTemplate tmpl() const
    {
        return ItemTemplate((int)rec().temp);
    } /* the template it was made from */
    /* one of the weapons there is only one of: a player should have no more than one. The template says so (an item that
       was changed has none any more) */
    bool is_rare_weapon() const;

    /* a new item from template temp (game/characters/creation.cpp); none for an
       unused template, a unique item that exists already or a full item
       pool (was god_create_item) */
    static Item create(int temp);
    /* the same; when it fails, logs "god_create_item failed in <where>" */
    static Item create_or_log(int temp, const char *where);
    /* the same for an NPC's equipment: an evil owner may get a rare
       weapon instead, weapons come worn (was pop_create_item) */
    static Item create_for(int temp, Character owner);
    /* onto tile x, y if it is free (no one there, no item, no wall,
       deathtrap or floor sprite), with its light (game/world/placement.cpp, was
       god_drop_item) */
    bool drop_at(int x, int y) const;
    /* onto x, y or the first free tile around it reachable from there
       (was god_drop_item_fuzzy) */
    bool drop_near(int x, int y) const;
    /* 1 switched on, 0 not: which of its two lights, ages, pictures, ... counts */
    int on() const
    {
        return rec().active ? 1 : 0;
    }
    /* the light it gives as it is, switched on or off */
    int light_now() const
    {
        return rec().light[on()];
    }
    /* its light onto the map where it lies (1), or off it (-1) */
    void shine(int sign) const;
    /* switched on for so many ticks, or off (0); where it lies the light changes with it */
    void switch_to(unsigned int ticks) const;
    /* a step further worn, if its age or damage is beyond the limit: worth and good for less, after the fifth
       (damage_state) it should go. false: not yet (game/items/item_tick.cpp) */
    bool step_down() const;
    /* its placement lets it be worn in slot n (WN_*), whatever else is
       worn (game/characters/inventory.cpp) */
    bool fits_slot(int n) const;

    /* what its driver's kind (game/items/item_kind.h) makes of it:
       c uses it (game/items/item_use.cpp, was use_driver): the special
       use, then activating/deactivating and using up; c may be no one
       (the world: item_tick, a lever). carried: from the hand or the
       backpack, else on the ground (refused while someone stands on it).
       Sets c's cerrno. */
    void use(Character c, bool carried) const;
    /* c steps onto it, and off again (items/item_step.cpp, were
       step_driver/step_driver_remove) */
    int step_on(Character c) const;
    void step_off(Character c) const;
    /* its timer ran out (IF_EXPIREPROC; items/item_tick.cpp, was expire_driver) */
    void expire() const;
    /* the extra text c gets on looking at it (IF_LOOKSPECIAL; items/item_look.cpp,
       was look_driver) */
    void look_more(Character c) const;
    /* tell viewer what Identify shows about it: its stat bonuses, armor,
       weapon, light, needed level (game/skills/skill_driver.cpp; was
       item_info; look: on looking at an identified item) */
    void identify_to(Character viewer, int look) const;
    /* tell viewer what it sees looking at it (game/characters/look.cpp; the viewer's
       look_at checks first that it can see it) */
    void describe_to(Character viewer) const;

    /* whether it may be given away or stored (not a lag scroll or a quest
       item); true for no item (game/characters/inventory.cpp, was do_maygive) */
    bool may_give() const;
    /* something a quest asks for, there for one player only (quests/quest_items.h) */
    bool is_quest_item() const;
    /* what it is worth, in silver; 0 for no item (was do_item_value) */
    int value() const;
};

inline SlotRange<Character, Item, InventoryArray> Character::inventory() const
{
    return SlotRange<Character, Item, InventoryArray>(*this);
}
inline SlotRange<Character, Item, WornArray> Character::worn() const
{
    return SlotRange<Character, Item, WornArray>(*this);
}
inline SlotRange<Character, Item, SpellArray> Character::spells() const
{
    return SlotRange<Character, Item, SpellArray>(*this);
}
inline SlotRange<Character, Item, DepotArray> Character::depot() const
{
    return SlotRange<Character, Item, DepotArray>(*this);
}

#endif
