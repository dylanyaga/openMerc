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
 * A character's values: recomputed from its base values, worn items and
 * spells (recompute), regenerated and used up every tick (regenerate), and
 * raised with experience points or lowered on death (raise_*, lower_*;
 * the costs are core/raise_cost.h). Declared in core/entity/character.h.
 */
#include <stdio.h>

#include "core/server.h"
#include "game/characters/character_rules.h"
#include "game/items/item_data.h"
#include "game/actions/action.h"
#include "core/entity.h"
#include "core/raise_cost.h"
#include "app/game.h"
#include "app/game_log.h"
#include "game/effects/effect_kind.h"
#include "game/skills/skill_driver.h"
#include "game/characters/stat.h"

namespace {

/* what a character's worn items and spells add up to before the limits */
struct Sums {
    int attrib[MAXATTRIB] = {};
    int skill[MAXSKILL] = {};
    int hp = 0, end = 0, mana = 0, weapon = 0, armor = 0, light = 0, gethit = 0, infra = 0, sublight = 0;
};

int bounded(int v, int lo, int hi)
{
    if (v < lo) {
        v = lo;
    }
    if (v > hi) {
        v = hi;
    }
    return v;
}

/* standing in a no-magic place takes the magic away, leaving it gives it back */
void settle_magic(Character c)
{
    int m = XY2M(c->x, c->y);

    if (Tile(m).has(MF_NOMAGIC) && !c.wears(IT_SUN_AMULET) && !c.wears(IT_BLACKSUN_AMULET)) {
        if (!c.has(CF_NOMAGIC)) {
            c->flags |= CF_NOMAGIC;
            c.remove_spells();
            c.log(0, "You feel your magic fail.\n");
        }
    } else {
        if (c.has(CF_NOMAGIC)) {
            c->flags &= ~CF_NOMAGIC;
            c.update();
            c.log(0, "You feel your magic return.\n");
        }
    }
}

/* the dynamic parts and the values built from the items start at nothing */
void clear_dynamic(Character c)
{
    for (int n = 0; n < MAXATTRIB; n++) {
        c->attrib[n][ST_DYNAMIC] = 0;
    }
    c->hp[ST_DYNAMIC] = 0;
    c->end[ST_DYNAMIC] = 0;
    c->mana[ST_DYNAMIC] = 0;
    for (int n = 0; n < MAXSKILL; n++) {
        c->skill[n][ST_DYNAMIC] = 0;
    }
    c->armor = 0;
    c->weapon = 0;
    c->gethit_dam = 0;
    c->stunned = 0;
    c->light = 0;
}

/* what the worn items give (an active item gives its active values) */
void add_worn_items(Character c, Sums &s)
{
    int n, m, z;

    for (n = 0; n < MAXWORN; n++) {
        if (!c->worn[n]) {
            continue;
        }
        m = c->worn[n];
        Item it(m);

        if (!c.has(CF_NOMAGIC)) {
            for (z = 0; z < MAXATTRIB; z++) {
                if (it->active) {
                    s.attrib[z] += it->attrib[z][IB_ACTIVE];
                } else {
                    s.attrib[z] += it->attrib[z][IB_WORN];
                }
            }

            if (it->active) {
                s.hp += it->hp[IB_ACTIVE];
            } else {
                s.hp += it->hp[IB_WORN];
            }

            if (it->active) {
                s.end += it->end[IB_ACTIVE];
            } else {
                s.end += it->end[IB_WORN];
            }

            if (it->active) {
                s.mana += it->mana[IB_ACTIVE];
            } else {
                s.mana += it->mana[IB_WORN];
            }

            for (z = 0; z < MAXSKILL; z++) {
                if (it->active) {
                    s.skill[z] += it->skill[z][IB_ACTIVE];
                } else {
                    s.skill[z] += it->skill[z][IB_WORN];
                }
            }
        }

        if (it->active) {
            s.armor += it->armor[1];
            s.gethit += it->gethit_dam[1];
            if (it->weapon[1] > s.weapon) {
                s.weapon = it->weapon[1];
            }
            if (it->light[1] > s.light) {
                s.light = it->light[1];
            } else if (it->light[1] < 0) {
                s.sublight -= it->light[1];
            }
        } else {
            s.armor += it->armor[0];
            s.gethit += it->gethit_dam[0];
            if (it->weapon[0] > s.weapon) {
                s.weapon = it->weapon[0];
            }
            if (it->light[0] > s.light) {
                s.light = it->light[0];
            } else if (it->light[0] < 0) {
                s.sublight -= it->light[0];
            }
        }
    }
}

/* what the spells give, and what they do to regeneration, sprite and sight */
void add_spells(Character c, Sums &s)
{
    int n, m, z;

    for (n = 0; n < MAXSPELL; n++) {
        if (!c->spell[n]) {
            continue;
        }
        m = c->spell[n];
        Item it(m);

        for (z = 0; z < MAXATTRIB; z++) {
            s.attrib[z] += it->attrib[z][IB_ACTIVE];
        }

        s.hp += it->hp[IB_ACTIVE];
        s.end += it->end[IB_ACTIVE];
        s.mana += it->mana[IB_ACTIVE];

        for (z = 0; z < MAXSKILL; z++) {
            s.skill[z] += it->skill[z][IB_ACTIVE];
        }

        s.armor += it->armor[1];
        s.weapon += it->weapon[1];
        if (it->light[1] > s.light) {
            s.light = it->light[1];
        } else if (it->light[1] < 0) {
            s.sublight -= it->light[1];
        }

        if (it->temp == SK_STUN || it->temp == SK_WARCRY_STUN) {
            c->stunned = 1;
        }

        if (it->hp[IB_WORN] < 0) {
            c->flags |= CF_NOHPREG;
        }
        if (it->end[IB_WORN] < 0) {
            c->flags |= CF_NOENDREG;
        }
        if (it->mana[IB_WORN] < 0) {
            c->flags |= CF_NOMANAREG;
        }

        if (it->sprite_override) {
            c->sprite_override = it->sprite_override;
        }

        if (it->temp == IT_INFRA_GREEN) {
            s.infra |= 1;
        }
        if (it->temp == IT_INFRA_RED) {
            s.infra |= 2;
        }
        if (it->temp == IT_INFRA_BLUE) {
            s.infra |= 4;
        }
        if (it->temp == IT_INFRA_BROWN) {
            s.infra |= 8;
        }
    }
}

/* attributes, hitpoints, endurance and mana: bare + preset + the items', kept within limits */
void set_attribute_and_pool_totals(Character c, Sums &s)
{
    for (int z = 0; z < MAXATTRIB; z++) {
        s.attrib[z] = bounded((int)c->attrib[z][ST_BARE] + (int)c->attrib[z][ST_PRESET] + s.attrib[z], 1, 250);
        c->attrib[z][ST_TOTAL] = s.attrib[z];
    }

    s.hp = bounded((int)c->hp[ST_BARE] + (int)c->hp[ST_PRESET] + s.hp, 10, 999);
    c->hp[ST_TOTAL] = s.hp;

    s.end = bounded((int)c->end[ST_BARE] + (int)c->end[ST_PRESET] + s.end, 10, 999);
    c->end[ST_TOTAL] = s.end;

    s.mana = bounded((int)c->mana[ST_BARE] + (int)c->mana[ST_PRESET] + s.mana, 10, 999);
    c->mana[ST_TOTAL] = s.mana;
}

/* a player wearing all four infravision stones sees in the dark */
void settle_infravision(Character c, const Sums &s)
{
    if (c.is_player()) {
        if (s.infra == 15 && !c.has(CF_INFRARED)) {
            c->flags |= CF_INFRARED;
            c.log(0, "You can see in the dark!\n");
        }
        if (s.infra != 15 && c.has(CF_INFRARED) && !c.is_god()) {
            c->flags &= ~CF_INFRARED;
            c.log(0, "You can no longer see in the dark!\n");
        }
    }
}

/* skills (their attributes count a fifth), then armour, weapon, gethit and light */
void set_skill_and_fight_totals(Character c, Sums &s)
{
    for (int z = 0; z < MAXSKILL; z++) {
        s.skill[z] = (int)c->skill[z][ST_BARE] + (int)c->skill[z][ST_PRESET] + s.skill[z];

        s.skill[z] += ((int)c->attrib[skill_table[z].attrib[0]][ST_TOTAL] +
                       (int)c->attrib[skill_table[z].attrib[1]][ST_TOTAL] +
                       (int)c->attrib[skill_table[z].attrib[2]][ST_TOTAL]) /
                      5;

        s.skill[z] = bounded(s.skill[z], 1, 250);
        c->skill[z][ST_TOTAL] = s.skill[z];
    }

    c->armor = bounded(s.armor, 0, 250);
    c->weapon = bounded(s.weapon, 0, 250);
    c->gethit_dam = bounded(s.gethit, 0, 250);
    c->light = bounded(s.light - s.sublight, 0, 250);
}

/* how fast it acts: agility and strength, the mode (0 slow, 1 normal, 2 fast) */
void set_speed(Character c)
{
    int n = 10;

    if (c->mode == 0) {
        n = (c->attrib[AT_AGIL][ST_TOTAL] + c->attrib[AT_STREN][ST_TOTAL]) / 50 + c->speed_mod + 12;
    }
    if (c->mode == 1) // normal
    {
        n = (c->attrib[AT_AGIL][ST_TOTAL] + c->attrib[AT_STREN][ST_TOTAL]) / 50 + c->speed_mod + 14;
    }
    if (c->mode == 2) // fast
    {
        n = (c->attrib[AT_AGIL][ST_TOTAL] + c->attrib[AT_STREN][ST_TOTAL]) / 50 + c->speed_mod + 16;
    }

    c->speed = bounded(20 - n, 0, 19);
}

} // namespace

void Character::recompute() const
{
    Character c = *this;
    Sums s;
    unsigned long long prof;

    prof = game().profiler.start();

    c->flags &= ~(CF_NOHPREG | CF_NOENDREG | CF_NOMANAREG);
    c->sprite_override = 0;

    settle_magic(c);

    int oldlight = c->light;

    clear_dynamic(c);
    add_worn_items(c, s);

    s.armor += c->armor_bonus;
    s.weapon += c->weapon_bonus;
    s.gethit += c->gethit_bonus;
    s.light += c->light_bonus;

    if (!c.has(CF_NOMAGIC)) {
        add_spells(c, s);
    }

    set_attribute_and_pool_totals(c, s);
    settle_infravision(c, s);
    set_skill_and_fight_totals(c, s);
    set_speed(c);

    if (c->a_hp > to_milli(c->hp[ST_TOTAL])) {
        c->a_hp = to_milli(c->hp[ST_TOTAL]);
    }
    if (c->a_end > to_milli(c->end[ST_TOTAL])) {
        c->a_end = to_milli(c->end[ST_TOTAL]);
    }
    if (c->a_mana > to_milli(c->mana[ST_TOTAL])) {
        c->a_mana = to_milli(c->mana[ST_TOTAL]);
    }

    if (oldlight != c->light && c->used == USE_ACTIVE && c->x > 0 && c->x < MAPX && c->y > 0 && c->y < MAPY &&
        Tile::at(c->x, c->y).character() == c) {
        game().map.add_light(c->x, c->y, c->light - oldlight);
    }

    game().profiler.stop(7, prof);
}

bool Played::raise_attrib(int a) const
{
    return attrib_stat(a).raise(*this);
}

bool Played::raise_hp() const
{
    return hp_stat.raise(*this);
}

bool Player::lower_hp() const
{
    return hp_stat.lower(*this);
}

bool Player::lower_mana() const
{
    return mana_stat.lower(*this);
}

bool Played::raise_end() const
{
    return end_stat.raise(*this);
}

bool Played::raise_mana() const
{
    return mana_stat.raise(*this);
}

bool Played::raise_skill(int sk) const
{
    return skill_stat(sk).raise(*this);
}
