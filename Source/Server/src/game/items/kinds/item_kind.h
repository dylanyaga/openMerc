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
 * What an item does, by its driver (struct item's driver field, IDR_* in
 * itemdrivers.h): every driver has one ItemKind, a stateless object whose
 * virtual methods are the item's reactions. item_kind(nr) finds it
 * (item_kind.cpp's table). The kinds are in files by theme
 * (game/items/kinds/), their objects declared in kinds.h; families share a
 * class built from parts (UserKind, FloorKind and others).
 *
 * A method a kind doesn't override is the "unknown driver" case: it logs
 * that and does nothing (use and step return 0).
 *
 * Adding a behaviour: an object (or, with code of its own, a class) in the
 * file of its theme, declared in kinds.h, and its driver's row in
 * item_kind.cpp.
 */
#ifndef OPENMERC_ITEMS_KINDS_ITEM_KIND_H
#define OPENMERC_ITEMS_KINDS_ITEM_KIND_H

class Character;
class Item;
struct Stat;

class ItemKind {
  public:
    /* IF_USESPECIAL items: c uses it (c may be no one: the world itself,
       e.g. a lever's door); 1 = it worked, 0 = it failed (Item::use() sets
       the character's error state from it) */
    virtual int use(Character c, Item it) const;
    /* c steps onto it (act.cpp), and off again */
    virtual int step(Character c, Item it) const;
    virtual void step_off(Character c, Item it) const;
    /* its timer ran out */
    virtual void expire(Item it) const;
    /* extra text when c looks at it (IF_LOOKSPECIAL) */
    virtual void look(Character c, Item it) const;
    /* what a kind adds at the end of an ordinary look (Item::describe_to);
       by default nothing */
    virtual void describe_more(Character viewer, Item it) const;
    /* what its holder is told when it wears down to state 1-5 (the text
       takes its reference and where it is); by default it grows old
       (item_tick.cpp) */
    virtual const char *wear_message(int state) const;
    /* whether using it takes someone */
    virtual bool needs_user() const
    {
        return false;
    }
    /* whether it ages on this tick (clock: the carried items' clock) while
       in a backpack; by default every tick */
    virtual bool ages_in_backpack(int clock) const;

  protected:
    ~ItemKind() = default;
};

/* the kind of driver nr; one that knows nothing for an unknown driver */
const ItemKind &item_kind(int nr);

#endif
