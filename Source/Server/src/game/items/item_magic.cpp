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
#include "game/skills/ability.h"
#include "game/items/items.h"
#include "core/raise_cost.h"
#include "app/game_log.h"
#include "game/skills/skill_driver.h"

int SkillScrollKind::use(Character c, Item it) const
{
    int nr, pts, v;

    nr = it.data(IDD_SCROLL_SKILL);

    if (c->skill[nr][0]) {
        if (it.data(IDD_SCROLL_NEWONLY)) {
            c.log(0, "You already know %s.\n", skilltab[nr].name);
            return 0;
        }
        v = c->skill[nr][0];
        if (v >= c->skill[nr][2]) {
            c.log(0, "You cannot raise %s any higher.\n", skilltab[nr].name);
            return 0;
        }
        c.log(1, "Raised %s by one.\n", skilltab[nr].name);
        chlog(c.nr(), "Used scroll to raise %s by one", skilltab[nr].name);
        pts = RaiseCost::skill(v, c->skill[nr][3]);
        c->points_tot += pts;
        c->skill[nr][0]++;

        c.check_new_level();
    } else if (!c->skill[nr][2]) {
        c.log(0, "This scroll teaches %s, which you cannot learn.\n", skilltab[nr].name);
        return 0;
    } else {
        c->skill[nr][0] = 1;
        c.log(1, "You learned %s!\n", skilltab[nr].name);
        chlog(c.nr(), "Used scroll to learn %s", skilltab[nr].name);
    }

    it->used = USE_EMPTY;
    c.release(it);

    c.update();

    return 1;
}

int AttribScrollKind::use(Character c, Item it) const
{
    int nr, pts, v;

    nr = it.data(IDD_SCROLL_ATTRIB);

    v = c->attrib[nr][0];
    if (v >= c->attrib[nr][2]) {
        c.log(0, "You cannot raise %s any higher.\n", at_name[nr]);
        return 0;
    }
    c.log(1, "Raised %s by one.\n", at_name[nr]);
    chlog(c.nr(), "Used scroll to raise %s by one", at_name[nr]);

    pts = RaiseCost::attrib(v, c->attrib[nr][3]);
    c->points_tot += pts;
    c->attrib[nr][0]++;

    c.check_new_level();

    it->used = USE_EMPTY;
    c.release(it);

    c.update();

    return 1;
}

int HpScrollKind::use(Character c, Item it) const
{
    int am, pts = 0, v, n;

    am = it.data(IDD_SCROLL_AMOUNT);

    v = c->hp[0];
    if (v >= c->hp[2]) {
        c.log(0, "You cannot raise Hitpoints any higher.\n");
        return 0;
    }
    c.log(1, "Raised Hitpoints by %d.\n", am);
    chlog(c.nr(), "Used scroll to raise Hitpoints by %d", am);

    for (n = 0; n < am; n++) {
        pts += RaiseCost::hp(n + v, c->hp[3]);
    }
    c->points_tot += pts;
    c->hp[0] += am;

    c.check_new_level();

    it->used = USE_EMPTY;
    c.release(it);

    c.update();

    return 1;
}

int EndScrollKind::use(Character c, Item it) const
{
    int am, pts = 0, v, n;

    am = it.data(IDD_SCROLL_AMOUNT);

    v = c->end[0];
    if (v >= c->end[2]) {
        c.log(0, "You cannot raise Endurance any higher.\n");
        return 0;
    }
    c.log(1, "Raised Endurance by %d.\n", am);
    chlog(c.nr(), "Used scroll to raise Endurance by %d", am);

    for (n = 0; n < am; n++) {
        pts += RaiseCost::end(n + v, c->end[3]);
    }
    c->points_tot += pts;
    c->end[0] += am;

    c.check_new_level();

    it->used = USE_EMPTY;
    c.release(it);

    c.update();

    return 1;
}

int ManaScrollKind::use(Character c, Item it) const
{
    int am, pts = 0, v, n;

    am = it.data(IDD_SCROLL_AMOUNT);

    v = c->mana[0];
    if (v >= c->mana[2]) {
        c.log(0, "You cannot raise Mana any higher.\n");
        return 0;
    }
    c.log(1, "Raised Mana by %d.\n", am);
    chlog(c.nr(), "Used scroll to raise Mana by %d", am);

    for (n = 0; n < am; n++) {
        pts += RaiseCost::mana(n + v, c->mana[3]);
    }
    c->points_tot += pts;
    c->mana[0] += am;

    c.check_new_level();

    it->used = USE_EMPTY;
    c.release(it);

    c.update();

    return 1;
}

int SkuaWeaponKind::use(Character c, Item it) const
{
    if (c->worn[WN_RHAND] != (unsigned int)it.nr()) {
        c.log(0, "You cannot use Skua's weapon if you're not wielding it.\n");
        return 0;
    }

    if (c.is_purple()) {
        c.log(0, "How dare you to call on Skua to help you? Slave of the Purple One!\n");
        c.log(0, "Your weapon vanished.\n");
        c->worn[WN_RHAND] = 0;
        it->used = USE_EMPTY;
    } else {
        c.log(0, "You feel Skua's presence protect you.\n");
        c.log(0, "He takes away His weapon and replaces it by a common one.\n");
        spell_from_item(c.nr(), it.nr());
        it->used = USE_EMPTY;
        Item common = Item::create(it.data(IDD_WEAPON_REPLACE));
        common->carried = c.nr();
        c->worn[WN_RHAND] = common.nr();
        common->flags |= IF_UPDATE;
    }

    return 1;
}

int PurpleWeaponKind::use(Character c, Item it) const
{
    if (c->worn[WN_RHAND] != (unsigned int)it.nr()) {
        c.log(0, "You cannot use the Purple One's weapon if you're not wielding it.\n");
        return 0;
    }

    if (!(c.is_purple())) {
        c.log(0, "How dare you to call on the Purple One to help you? Slave of Skua!\n");
        c.log(0, "Your weapon vanished.\n");
        c->worn[WN_RHAND] = 0;
        it->used = USE_EMPTY;
    } else {
        c.log(0, "You feel the Purple One's presence protect you.\n");
        c.log(0, "He takes away His weapon and replaces it by a common one.\n");
        spell_from_item(c.nr(), it.nr());
        it->used = USE_EMPTY;
        Item common = Item::create(it.data(IDD_WEAPON_REPLACE));
        common->carried = c.nr();
        c->worn[WN_RHAND] = common.nr();
        common->flags |= IF_UPDATE;
    }

    return 1;
}

int SpellScrollKind::use(Character c, Item it) const
{
    int spell, power, charges, ret;

    spell = it.data(IDD_SPELL_SPELL);
    power = it.data(IDD_SPELL_POWER);
    charges = it.data(IDD_SPELL_CHARGES);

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
    } else if (!player_or_ghost(c.nr(), target.nr())) {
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
        if (chance_base(c.nr(), power, 10, target->skill[SK_RESIST][5])) {
            ret = 1;
        } else {
            ret = ::spell(SK_CURSE)->cast(c, target, power);
        }
        break;
    case SK_STUN:
        if (chance_base(c.nr(), power, 12, target->skill[SK_RESIST][5])) {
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
        it.set_data(IDD_SPELL_CHARGES, charges);
        it->value /= 2;
        if (charges < 1) {
            return 1;
        }
    }

    return 0;
}
