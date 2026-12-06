/*
 * BloodPentaKind (game/items/kinds/item_kind.h).
 */
#ifndef OPENMERC_ITEMS_KINDS_USER_BLOOD_PENTA_BLOOD_PENTA_KIND_H
#define OPENMERC_ITEMS_KINDS_USER_BLOOD_PENTA_BLOOD_PENTA_KIND_H

#include "game/items/kinds/user/user_kind.h"

/* Black Stronghold blood pentagram (item_pentagram.cpp) */
class BloodPentaKind : public UserKind {
  public:
    int use_by(Character c, Item it) const override;
    void expire(Item it) const override;
};

#endif
