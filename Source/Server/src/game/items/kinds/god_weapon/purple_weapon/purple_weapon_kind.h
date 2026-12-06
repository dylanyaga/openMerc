/*
 * PurpleWeaponKind (game/items/kinds/item_kind.h).
 */
#ifndef OPENMERC_ITEMS_KINDS_GOD_WEAPON_PURPLE_WEAPON_PURPLE_WEAPON_KIND_H
#define OPENMERC_ITEMS_KINDS_GOD_WEAPON_PURPLE_WEAPON_PURPLE_WEAPON_KIND_H

#include "game/items/kinds/god_weapon/god_weapon_kind.h"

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

#endif
