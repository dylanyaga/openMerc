/*
 * Item: a handle on an item record (game_world().items, struct item in data.h).
 * See core/entity.h.
 */
#ifndef OPENMERC_ENTITY_ITEM_H
#define OPENMERC_ENTITY_ITEM_H

#include "core/data.h"
#include "core/entity/ids.h"
#include "core/entity/character.h"
#include "core/entity/templates.h"

class Item {
  public:
    /* every item in use (used != USE_EMPTY), from 1 in index order */
    static UsedRange<Item, MAXITEM> all()
    {
        return {};
    }

    constexpr Item() = default;
    constexpr explicit Item(ItemId id) : id_(id)
    {}
    constexpr explicit Item(int in) : id_(in)
    {}

    constexpr ItemId id() const
    {
        return id_;
    }
    constexpr int nr() const
    {
        return id_.value;
    }
    constexpr explicit operator bool() const
    {
        return id_.value != 0;
    }

    struct item &rec() const
    {
        return game_world().items[id_.value];
    }
    struct item *operator->() const
    {
        return &game_world().items[id_.value];
    }

    constexpr bool sane() const
    {
        return id_.sane();
    }
    bool used() const
    {
        return rec().used != USE_EMPTY;
    }
    bool sane_used() const
    {
        return sane() && used();
    } /* IS_SANEUSEDITEM */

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

    /* a new item from template temp (game/creation.cpp); none for an
       unused template, a unique item that exists already or a full item
       pool (was god_create_item) */
    static Item create(int temp);
    /* the same; when it fails, logs "god_create_item failed in <where>" */
    static Item create_or_log(int temp, const char *where);
    /* the same for an NPC's equipment: an evil owner may get a rare
       weapon instead, weapons come worn (was pop_create_item) */
    static Item create_for(int temp, Character owner);
    /* onto tile x, y if it is free (no one there, no item, no wall,
       deathtrap or floor sprite), with its light (game/placement.cpp, was
       god_drop_item) */
    bool drop_at(int x, int y) const;
    /* onto x, y or the first free tile around it reachable from there
       (was god_drop_item_fuzzy) */
    bool drop_near(int x, int y) const;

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
    /* tell viewer what it sees looking at it (game/look.cpp; the viewer's
       look_at checks first that it can see it) */
    void describe_to(Character viewer) const;

    /* whether it may be given away or stored (not a lag scroll); true for
       no item (game/inventory.cpp, was do_maygive) */
    bool may_give() const;
    /* what it is worth, in silver; 0 for no item (was do_item_value) */
    int value() const;

    constexpr bool operator==(const Item &o) const
    {
        return id_ == o.id_;
    }

  private:
    ItemId id_;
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

inline Item Character::held_item() const
{
    unsigned int in = rec().citem;
    return in & 0x80000000 ? Item() : Item((int)in);
}

#endif
