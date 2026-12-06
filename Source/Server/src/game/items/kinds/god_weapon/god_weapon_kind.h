/*
 * GodWeaponKind (game/items/kinds/item_kind.h).
 */
#ifndef OPENMERC_ITEMS_KINDS_GOD_WEAPON_GOD_WEAPON_KIND_H
#define OPENMERC_ITEMS_KINDS_GOD_WEAPON_GOD_WEAPON_KIND_H

#include "game/items/kinds/item_kind.h"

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

#endif
