/*
 * What an item does, by its driver (struct item's driver field, IDR_* in
 * itemdrivers.h): every driver has one ItemKind, a stateless object whose
 * virtual methods are the item's reactions. item_kind(nr) finds it
 * (item_kind.cpp's table). One class per file, each in its own folder
 * inside its parent's (game/items/kinds/: user/, inert/floor/, ...).
 *
 * A method a kind doesn't override is the "unknown driver" case: it logs
 * that and does nothing (use and step return 0). So a kind that can be
 * used to no effect on purpose derives from InertKind, and a kind that is
 * stepped on derives from FloorKind (stepping off does nothing unless it
 * overrides step_off), and a kind that needs someone to use it derives
 * from UserKind (it overrides use_by()).
 *
 * Adding a behaviour: a class in a new folder inside its parent's folder,
 * an object of it and its driver's row in kinds/item_kind.cpp.
 */
#ifndef OPENMERC_ITEMS_KINDS_ITEM_KIND_H
#define OPENMERC_ITEMS_KINDS_ITEM_KIND_H

class Character;
class Item;
class Stat;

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
