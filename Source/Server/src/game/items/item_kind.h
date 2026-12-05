/*
 * What an item does, by its driver (struct item's driver field, IDR_* in
 * itemdrivers.h): every driver has one ItemKind, a stateless object whose
 * virtual methods are the item's reactions. item_kind(nr) finds it
 * (item_kind.cpp's table); the kinds themselves are declared in items.h and
 * defined in the item_<area>.cpp files.
 *
 * A method a kind doesn't override is the "unknown driver" case: it logs
 * that and does nothing (use and step return 0). So a kind that can be
 * used to no effect on purpose derives from InertKind, and a kind that is
 * stepped on derives from FloorKind (stepping off does nothing unless it
 * overrides step_off).
 *
 * Adding a behaviour: declare the kind in items.h, define its methods in
 * the fitting item_<area>.cpp and give its driver a row in item_kind.cpp.
 */
#ifndef OPENMERC_ITEM_KIND_H
#define OPENMERC_ITEM_KIND_H

class Character;
class Item;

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

  protected:
    ~ItemKind() = default;
};

/* a use that does nothing (returns 0): drivers that are only stepped on,
   only looked at, or not used directly */
class InertKind : public ItemKind {
  public:
    int use(Character c, Item it) const override;
};

/* stepped on: step_off does nothing unless the kind overrides it */
class FloorKind : public InertKind {
  public:
    void step_off(Character c, Item it) const override;
};

/* the kind of driver nr; one that knows nothing for an unknown driver */
const ItemKind &item_kind(int nr);

#endif
