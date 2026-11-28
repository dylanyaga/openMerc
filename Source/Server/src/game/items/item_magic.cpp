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
#include "core/funcs.h"
#include "core/raise_cost.h"

int SkillScrollKind::use(Character c, Item it) const
{
    int cn = c.nr();
    int in = it.nr();
    int nr, pts, v;

    nr = world.items[in].data[IDD_SCROLL_SKILL];

    if (world.chars[cn].skill[nr][0]) {
        if (world.items[in].data[IDD_SCROLL_NEWONLY]) {
            Character(cn).log(0, "You already know %s.\n", skilltab[nr].name);
            return 0;
        }
        v = world.chars[cn].skill[nr][0];
        if (v >= world.chars[cn].skill[nr][2]) {
            Character(cn).log(0, "You cannot raise %s any higher.\n", skilltab[nr].name);
            return 0;
        }
        Character(cn).log(1, "Raised %s by one.\n", skilltab[nr].name);
        chlog(cn, "Used scroll to raise %s by one", skilltab[nr].name);
        pts = RaiseCost::skill(v, world.chars[cn].skill[nr][3]);
        world.chars[cn].points_tot += pts;
        world.chars[cn].skill[nr][0]++;

        Character(cn).check_new_level();
    } else if (!world.chars[cn].skill[nr][2]) {
        Character(cn).log(0, "This scroll teaches %s, which you cannot learn.\n", skilltab[nr].name);
        return 0;
    } else {
        world.chars[cn].skill[nr][0] = 1;
        Character(cn).log(1, "You learned %s!\n", skilltab[nr].name);
        chlog(cn, "Used scroll to learn %s", skilltab[nr].name);
    }

    world.items[in].used = USE_EMPTY;
    Character(cn).release(Item(in));

    Character(cn).update();

    return 1;
}

int AttribScrollKind::use(Character c, Item it) const
{
    int cn = c.nr();
    int in = it.nr();
    int nr, pts, v;

    nr = world.items[in].data[IDD_SCROLL_ATTRIB];

    v = world.chars[cn].attrib[nr][0];
    if (v >= world.chars[cn].attrib[nr][2]) {
        Character(cn).log(0, "You cannot raise %s any higher.\n", at_name[nr]);
        return 0;
    }
    Character(cn).log(1, "Raised %s by one.\n", at_name[nr]);
    chlog(cn, "Used scroll to raise %s by one", at_name[nr]);

    pts = RaiseCost::attrib(v, world.chars[cn].attrib[nr][3]);
    world.chars[cn].points_tot += pts;
    world.chars[cn].attrib[nr][0]++;

    Character(cn).check_new_level();

    world.items[in].used = USE_EMPTY;
    Character(cn).release(Item(in));

    Character(cn).update();

    return 1;
}

int HpScrollKind::use(Character c, Item it) const
{
    int cn = c.nr();
    int in = it.nr();
    int am, pts = 0, v, n;

    am = world.items[in].data[IDD_SCROLL_AMOUNT];

    v = world.chars[cn].hp[0];
    if (v >= world.chars[cn].hp[2]) {
        Character(cn).log(0, "You cannot raise Hitpoints any higher.\n");
        return 0;
    }
    Character(cn).log(1, "Raised Hitpoints by %d.\n", am);
    chlog(cn, "Used scroll to raise Hitpoints by %d", am);

    for (n = 0; n < am; n++) {
        pts += RaiseCost::hp(n + v, world.chars[cn].hp[3]);
    }
    world.chars[cn].points_tot += pts;
    world.chars[cn].hp[0] += am;

    Character(cn).check_new_level();

    world.items[in].used = USE_EMPTY;
    Character(cn).release(Item(in));

    Character(cn).update();

    return 1;
}

int EndScrollKind::use(Character c, Item it) const
{
    int cn = c.nr();
    int in = it.nr();
    int am, pts = 0, v, n;

    am = world.items[in].data[IDD_SCROLL_AMOUNT];

    v = world.chars[cn].end[0];
    if (v >= world.chars[cn].end[2]) {
        Character(cn).log(0, "You cannot raise Endurance any higher.\n");
        return 0;
    }
    Character(cn).log(1, "Raised Endurance by %d.\n", am);
    chlog(cn, "Used scroll to raise Endurance by %d", am);

    for (n = 0; n < am; n++) {
        pts += RaiseCost::end(n + v, world.chars[cn].end[3]);
    }
    world.chars[cn].points_tot += pts;
    world.chars[cn].end[0] += am;

    Character(cn).check_new_level();

    world.items[in].used = USE_EMPTY;
    Character(cn).release(Item(in));

    Character(cn).update();

    return 1;
}

int ManaScrollKind::use(Character c, Item it) const
{
    int cn = c.nr();
    int in = it.nr();
    int am, pts = 0, v, n;

    am = world.items[in].data[IDD_SCROLL_AMOUNT];

    v = world.chars[cn].mana[0];
    if (v >= world.chars[cn].mana[2]) {
        Character(cn).log(0, "You cannot raise Mana any higher.\n");
        return 0;
    }
    Character(cn).log(1, "Raised Mana by %d.\n", am);
    chlog(cn, "Used scroll to raise Mana by %d", am);

    for (n = 0; n < am; n++) {
        pts += RaiseCost::mana(n + v, world.chars[cn].mana[3]);
    }
    world.chars[cn].points_tot += pts;
    world.chars[cn].mana[0] += am;

    Character(cn).check_new_level();

    world.items[in].used = USE_EMPTY;
    Character(cn).release(Item(in));

    Character(cn).update();

    return 1;
}

int SkuaWeaponKind::use(Character c, Item it) const
{
    int cn = c.nr();
    int in = it.nr();

    if (world.chars[cn].worn[WN_RHAND] != (unsigned int)in) {
        Character(cn).log(0, "You cannot use Skua's weapon if you're not wielding it.\n");
        return 0;
    }

    if (world.chars[cn].kindred & KIN_PURPLE) {
        Character(cn).log(0, "How dare you to call on Skua to help you? Slave of the Purple One!\n");
        Character(cn).log(0, "Your weapon vanished.\n");
        world.chars[cn].worn[WN_RHAND] = 0;
        world.items[in].used = USE_EMPTY;
    } else {
        Character(cn).log(0, "You feel Skua's presence protect you.\n");
        Character(cn).log(0, "He takes away His weapon and replaces it by a common one.\n");
        spell_from_item(cn, in);
        world.items[in].used = USE_EMPTY;
        in = Item::create(world.items[in].data[IDD_WEAPON_REPLACE]).nr();
        world.items[in].carried = cn;
        world.chars[cn].worn[WN_RHAND] = in;
        world.items[in].flags |= IF_UPDATE;
    }

    return 1;
}

int PurpleWeaponKind::use(Character c, Item it) const
{
    int cn = c.nr();
    int in = it.nr();

    if (world.chars[cn].worn[WN_RHAND] != (unsigned int)in) {
        Character(cn).log(0, "You cannot use the Purple One's weapon if you're not wielding it.\n");
        return 0;
    }

    if (!(world.chars[cn].kindred & KIN_PURPLE)) {
        Character(cn).log(0, "How dare you to call on the Purple One to help you? Slave of Skua!\n");
        Character(cn).log(0, "Your weapon vanished.\n");
        world.chars[cn].worn[WN_RHAND] = 0;
        world.items[in].used = USE_EMPTY;
    } else {
        Character(cn).log(0, "You feel the Purple One's presence protect you.\n");
        Character(cn).log(0, "He takes away His weapon and replaces it by a common one.\n");
        spell_from_item(cn, in);
        world.items[in].used = USE_EMPTY;
        in = Item::create(world.items[in].data[IDD_WEAPON_REPLACE]).nr();
        world.items[in].carried = cn;
        world.chars[cn].worn[WN_RHAND] = in;
        world.items[in].flags |= IF_UPDATE;
    }

    return 1;
}

int SpellScrollKind::use(Character c, Item it) const
{
    int cn = c.nr();
    int in = it.nr();
    int spell, power, charges, ret, co;

    spell = world.items[in].data[IDD_SPELL_SPELL];
    power = world.items[in].data[IDD_SPELL_POWER];
    charges = world.items[in].data[IDD_SPELL_CHARGES];

    if (!charges) {
        Character(cn).log(0, "Nothing happened!\n");
        return 0;
    }

    if ((co = world.chars[cn].skill_target1)) {
        ;
    } else {
        co = cn;
    }

    if (!Character(cn).sees(Character(co))) {
        Character(cn).log(0, "You cannot see your target.\n");
        return 0;
    }

    if (spell == SK_CURSE || spell == SK_STUN) {
        if (!Character(cn).may_attack(Character(co), 1)) {
            chlog(cn, "Prevented from attacking %s (%d)", world.chars[co].name, co);
            return 0;
        }
    } else if (!player_or_ghost(cn, co)) {
        Character(cn).log(0, "Changed target of spell from %s to %s.\n", world.chars[co].name, world.chars[cn].name);
        co = cn;
    }

    switch (spell) {
    case SK_LIGHT:
        ret = ::spell(SK_LIGHT)->cast(Character(cn), Character(co), power);
        break;
    case SK_ENHANCE:
        ret = ::spell(SK_ENHANCE)->cast(Character(cn), Character(co), power);
        break;
    case SK_PROTECT:
        ret = ::spell(SK_PROTECT)->cast(Character(cn), Character(co), power);
        break;
    case SK_BLESS:
        ret = ::spell(SK_BLESS)->cast(Character(cn), Character(co), power);
        break;
    case SK_MSHIELD:
        ret = ::spell(SK_MSHIELD)->cast(Character(cn), Character(co), power);
        break;
    case SK_CURSE:
        if (chance_base(cn, power, 10, world.chars[co].skill[SK_RESIST][5])) {
            ret = 1;
        } else {
            ret = ::spell(SK_CURSE)->cast(Character(cn), Character(co), power);
        }
        break;
    case SK_STUN:
        if (chance_base(cn, power, 12, world.chars[co].skill[SK_RESIST][5])) {
            ret = 1;
        } else {
            ret = ::spell(SK_STUN)->cast(Character(cn), Character(co), power);
        }
        break;
    default:
        ret = 0;
    }

    if (ret) {
        charges--;
        world.items[in].data[IDD_SPELL_CHARGES] = charges;
        world.items[in].value /= 2;
        if (charges < 1) {
            return 1;
        }
    }

    return 0;
}
