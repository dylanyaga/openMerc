/*
 * SpellScrollKind (game/items/kinds/user/spell_scroll/spell_scroll_kind.h).
 */
#include "core/server.h"
#include "game/items/items.h"
#include "game/items/kinds/user/spell_scroll/spell_scroll_kind.h"
#include "game/items/item_data.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game/skills/spell/spell.h"
#include "game/skills/ability.h"
#include "core/raise_cost.h"
#include "app/game_log.h"
#include "game/skills/skill_driver.h"
#include "game/stat.h"

void SpellScrollKind::look(Character c, Item it) const
{
    int n;

    c.log(1, "%s\n", it->description);

    n = SpellData(it).charges();

    c.log(1, "There are %d charge%s left.\n", n, n == 1 ? "s" : "");
}

int SpellScrollKind::use_by(Character c, Item it) const
{
    int spell, power, charges, ret;

    spell = SpellData(it).spell();
    power = SpellData(it).power();
    charges = SpellData(it).charges();

    if (!charges) {
        c.log(0, "Nothing happened!\n");
        return 0;
    }

    Character target(c->skill_target1);
    if (!target) {
        target = c;
    }

    if (!c.sees(target)) {
        c.log(0, "You cannot see your target.\n");
        return 0;
    }

    if (spell == SK_CURSE || spell == SK_STUN) {
        if (!c.may_attack(target, 1)) {
            chlog(c.nr(), "Prevented from attacking %s (%d)", target->name, target.nr());
            return 0;
        }
    } else if (!c.player_or_ghost(target)) {
        c.log(0, "Changed target of spell from %s to %s.\n", target->name, c->name);
        target = c;
    }

    switch (spell) {
    case SK_LIGHT:
        ret = ::spell(SK_LIGHT)->cast(c, target, power);
        break;
    case SK_ENHANCE:
        ret = ::spell(SK_ENHANCE)->cast(c, target, power);
        break;
    case SK_PROTECT:
        ret = ::spell(SK_PROTECT)->cast(c, target, power);
        break;
    case SK_BLESS:
        ret = ::spell(SK_BLESS)->cast(c, target, power);
        break;
    case SK_MSHIELD:
        ret = ::spell(SK_MSHIELD)->cast(c, target, power);
        break;
    case SK_CURSE:
        if (c.chance_base(power, 10, target->skill[SK_RESIST][ST_TOTAL])) {
            ret = 1;
        } else {
            ret = ::spell(SK_CURSE)->cast(c, target, power);
        }
        break;
    case SK_STUN:
        if (c.chance_base(power, 12, target->skill[SK_RESIST][ST_TOTAL])) {
            ret = 1;
        } else {
            ret = ::spell(SK_STUN)->cast(c, target, power);
        }
        break;
    default:
        ret = 0;
    }

    if (ret) {
        charges--;
        SpellData(it).set_charges(charges);
        it->value /= 2;
        if (charges < 1) {
            return 1;
        }
    }

    return 0;
}
