/*
 * UserKind (game/items/kinds/item_kind.h).
 */
#ifndef OPENMERC_ITEMS_KINDS_USER_USER_KIND_H
#define OPENMERC_ITEMS_KINDS_USER_USER_KIND_H

#include "game/items/kinds/item_kind.h"

/* a kind that needs someone to use it: use() with no one answers nobody()
   (0 unless the kind says otherwise), else it is use_by() */
class UserKind : public ItemKind {
  public:
    int use(Character c, Item it) const final;

  protected:
    static bool hand_over(Character c, Item it, Item made, const char *full);
    static int is_nolab_item(int in);
    /* c (someone) uses it */
    virtual int use_by(Character c, Item it) const = 0;
    /* what using it with no one answers */
    virtual int nobody(Item it) const;
};

#endif
