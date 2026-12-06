/*
 * SkuaWeaponKind (game/items/kinds/item_kind.h).
 */
#ifndef OPENMERC_ITEMS_KINDS_GOD_WEAPON_SKUA_WEAPON_SKUA_WEAPON_KIND_H
#define OPENMERC_ITEMS_KINDS_GOD_WEAPON_SKUA_WEAPON_SKUA_WEAPON_KIND_H

#include "game/items/kinds/god_weapon/god_weapon_kind.h"

/* Skua's weapons: not for the purple (item_magic.cpp) */
class SkuaWeaponKind final : public GodWeaponKind {
  protected:
    bool serves(Character c) const override;
    const char *not_wielded() const override
    {
        return "You cannot use Skua's weapon if you're not wielding it.\n";
    }
    const char *how_dare() const override
    {
        return "How dare you to call on Skua to help you? Slave of the Purple One!\n";
    }
    const char *protected_by() const override
    {
        return "You feel Skua's presence protect you.\n";
    }
};

#endif
