/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/*
 * The steps spells and skills are made of (spell_steps.cpp): paying mana or
 * endurance, the focus roll, exhaustion, and what changes a spell's power.
 * The per-character ones are Character methods (chance_base,
 * player_or_ghost).
 */

#include "core/server.h"
#include "Common/pictures.h"
#include "core/helper.h"
#include "game/skills/spell_steps.h"

int Character::player_or_ghost(Character co) const
{
    Character cn = *this;
    if (!cn.is_player()) {
        return 1;
    }
    if (co.is_player()) {
        return 1;
    }
    if (co->npc_state.master == cn.nr()) {
        return 1;
    }

    return 0;
}

int spellcost(Character cn, int cost)
{
    // concentrate:
    if (cn->skill[SK_CONCEN][ST_BARE]) {
        int t;

        t = cost * cn->skill[SK_CONCEN][ST_TOTAL] / 300;
        if (t > cost) {
            cost = 1;
        } else {
            cost -= t;
        }
    }
    if (cost * 1000 > cn->a_mana) {
        cn.log(0, "You don't have enough mana.\n");
        return -1;
    }
    cn->a_mana -= cost * 1000;
    return 0;
}

int pay_endurance(Character cn, int points, const char *too_exhausted)
{
    if (cn->a_end < to_milli(points)) {
        cn.log(0, "%s", too_exhausted);
        return -1;
    }
    cn->a_end -= to_milli(points);
    return 0;
}

int Character::chance_base(int skill, int d20, int power) const
{
    Character cn = *this;
    int chance;

    chance = d20 * skill / max(1, power);

    if (cn.is_player()) {
        if (cn->luck < 0) {
            chance += cn->luck / 500 - 1;
        }
    }

    if (chance < 0) {
        chance = 0;
    }
    if (chance > 18) {
        chance = 18;
    }

    if (RANDOM(20) > chance || power > skill + (skill / 2)) {
        cn.log(0, "You lost your focus!\n");
        return -1;
    }
    return 0;
}

int chance(Character cn, int d20)
{
    if (cn.is_player()) {
        if (cn->luck < 0) {
            d20 += cn->luck / 500 - 1;
        }
    }

    if (d20 < 0) {
        d20 = 0;
    }
    if (d20 > 18) {
        d20 = 18;
    }

    if (RANDOM(20) > d20) {
        cn.log(0, "You lost your focus!\n");
        return -1;
    }
    return 0;
}

int spell_immunity(int power, int immun)
{
    immun /= 2;
    if (power <= immun) {
        return 1;
    } else {
        return power - immun;
    }
}

int spell_race_mod(int power, int kindred)
{
    int percent;

    if (kindred & KIN_ARCHHARAKIM) {
        percent = 105;
    } else if (kindred & KIN_ARCHTEMPLAR) {
        percent = 95;
    } else if (kindred & KIN_SORCERER) {
        percent = 110;
    } else if (kindred & KIN_WARRIOR) {
        percent = 110;
    } else if (kindred & KIN_SEYAN_DU) {
        percent = 95;
    } else if (kindred & KIN_HARAKIM) {
        percent = 100;
    } else if (kindred & KIN_MERCENARY) {
        percent = 105;
    } else if (kindred & KIN_TEMPLAR) {
        percent = 90;
    } else {
        percent = 100;
    }

    if (globals()->newmoon) {
        percent -= 15;
    }
    if (globals()->fullmoon) {
        percent += 15;
    }

    return power * percent / 100; /* as fractions, 20 * 0.80 came out as 15 */
}

int is_exhausted(Character cn)
{
    if (cn.has_spell(SK_BLAST)) {
        cn.log(0, "You are still exhausted from your last spell!\n");
        return 1;
    }
    return 0;
}

void add_exhaust(Character cn, int len)
{
    Item spell_item = Item::create_or_log(IT_BLANK, "add_exhaust");
    if (!spell_item) {
        return;
    }

    copy_text(spell_item->name, "Spell Exhaustion");
    spell_item->flags |= IF_SPELL;
    spell_item->sprite[1] = (unsigned short)game().sprites.number(Picture::exhaustion);
    spell_item->duration = spell_item->active = len;
    spell_item->temp = SK_BLAST;
    spell_item->power = 255;

    cn.add_effect(spell_item);
}

int spellpower(Character cn)
{
    return cn->attrib[AT_AGIL][ST_BARE] + cn->attrib[AT_STREN][ST_BARE] + cn->attrib[AT_INT][ST_BARE] +
           cn->attrib[AT_WILL][ST_BARE] + cn->attrib[AT_BRAVE][ST_BARE];
}
