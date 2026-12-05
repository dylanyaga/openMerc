/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

 **************************************************************************/

/* Scrolls, spell scrolls, and calling on Skua or the Purple One through their weapons. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core/server.h"
#include "game/items/item_data.h"
#include "game/skills/ability.h"
#include "game/items/items.h"
#include "core/raise_cost.h"
#include "app/game_log.h"
#include "game/skills/skill_driver.h"

int RaiseScrollKind::use(Character c, Item it) const
{
    if (!raise(c, it)) {
        return 0;
    }

    it->used = USE_EMPTY;
    c.release(it);

    c.update();

    return 1;
}

bool SkillScrollKind::raise(Character c, Item it) const
{
    int nr, pts, v;

    nr = ScrollData(it).skill();

    if (c->skill[nr][ST_BARE]) {
        if (ScrollData(it).newonly()) {
            c.log(0, "You already know %s.\n", skilltab[nr].name);
            return false;
        }
        v = c->skill[nr][ST_BARE];
        if (v >= c->skill[nr][ST_MAX]) {
            c.log(0, "You cannot raise %s any higher.\n", skilltab[nr].name);
            return false;
        }
        c.log(1, "Raised %s by one.\n", skilltab[nr].name);
        chlog(c.nr(), "Used scroll to raise %s by one", skilltab[nr].name);
        pts = RaiseCost::skill(v, c->skill[nr][ST_DIFFICULTY]);
        c->points_tot += pts;
        c->skill[nr][ST_BARE]++;

        c.check_new_level();
    } else if (!c->skill[nr][ST_MAX]) {
        c.log(0, "This scroll teaches %s, which you cannot learn.\n", skilltab[nr].name);
        return false;
    } else {
        c->skill[nr][ST_BARE] = 1;
        c.log(1, "You learned %s!\n", skilltab[nr].name);
        chlog(c.nr(), "Used scroll to learn %s", skilltab[nr].name);
    }

    return true;
}

bool AttribScrollKind::raise(Character c, Item it) const
{
    int nr, pts, v;

    nr = ScrollData(it).attrib();

    v = c->attrib[nr][ST_BARE];
    if (v >= c->attrib[nr][ST_MAX]) {
        c.log(0, "You cannot raise %s any higher.\n", at_name[nr]);
        return false;
    }
    c.log(1, "Raised %s by one.\n", at_name[nr]);
    chlog(c.nr(), "Used scroll to raise %s by one", at_name[nr]);

    pts = RaiseCost::attrib(v, c->attrib[nr][ST_DIFFICULTY]);
    c->points_tot += pts;
    c->attrib[nr][ST_BARE]++;

    c.check_new_level();

    return true;
}

bool PoolScrollKind::raise(Character c, Item it) const
{
    int am, pts = 0, v, n;

    am = ScrollData(it).amount();

    v = bare(c);
    if (v >= maximum(c)) {
        c.log(0, "You cannot raise %s any higher.\n", pool_name());
        return false;
    }
    c.log(1, "Raised %s by %d.\n", pool_name(), am);
    chlog(c.nr(), "Used scroll to raise %s by %d", pool_name(), am);

    for (n = 0; n < am; n++) {
        pts += cost(n + v, difficulty(c));
    }
    c->points_tot += pts;
    set_bare(c, v + am);

    c.check_new_level();

    return true;
}

int HpScrollKind::bare(Character c) const
{
    return c->hp[ST_BARE];
}

int HpScrollKind::maximum(Character c) const
{
    return c->hp[ST_MAX];
}

int HpScrollKind::difficulty(Character c) const
{
    return c->hp[ST_DIFFICULTY];
}

void HpScrollKind::set_bare(Character c, int v) const
{
    c->hp[ST_BARE] = v;
}

int HpScrollKind::cost(int v, int difficulty) const
{
    return RaiseCost::hp(v, difficulty);
}

int EndScrollKind::bare(Character c) const
{
    return c->end[ST_BARE];
}

int EndScrollKind::maximum(Character c) const
{
    return c->end[ST_MAX];
}

int EndScrollKind::difficulty(Character c) const
{
    return c->end[ST_DIFFICULTY];
}

void EndScrollKind::set_bare(Character c, int v) const
{
    c->end[ST_BARE] = v;
}

int EndScrollKind::cost(int v, int difficulty) const
{
    return RaiseCost::end(v, difficulty);
}

int ManaScrollKind::bare(Character c) const
{
    return c->mana[ST_BARE];
}

int ManaScrollKind::maximum(Character c) const
{
    return c->mana[ST_MAX];
}

int ManaScrollKind::difficulty(Character c) const
{
    return c->mana[ST_DIFFICULTY];
}

void ManaScrollKind::set_bare(Character c, int v) const
{
    c->mana[ST_BARE] = v;
}

int ManaScrollKind::cost(int v, int difficulty) const
{
    return RaiseCost::mana(v, difficulty);
}

int GodWeaponKind::use(Character c, Item it) const
{
    if (c->worn[WN_RHAND] != (unsigned int)it.nr()) {
        c.log(0, "%s", not_wielded());
        return 0;
    }

    if (!serves(c)) {
        c.log(0, "%s", how_dare());
        c.log(0, "Your weapon vanished.\n");
        c->worn[WN_RHAND] = 0;
        it->used = USE_EMPTY;
    } else {
        c.log(0, "%s", protected_by());
        c.log(0, "He takes away His weapon and replaces it by a common one.\n");
        c.spell_from_item(it);
        it->used = USE_EMPTY;
        Item common = Item::create(WeaponData(it).replace());
        common->carried = c.nr();
        c->worn[WN_RHAND] = common.nr();
        common->flags |= IF_UPDATE;
    }

    return 1;
}

bool SkuaWeaponKind::serves(Character c) const
{
    return !c.is_purple();
}

bool PurpleWeaponKind::serves(Character c) const
{
    return c.is_purple();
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
