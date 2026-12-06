/*
 * A character's values: recomputed from its base values, worn items and
 * spells (recompute), regenerated and used up every tick (regenerate), and
 * raised with experience points or lowered on death (raise_*, lower_*;
 * the costs are core/raise_cost.h). Declared in core/entity/character/character.h.
 */
#include <stdio.h>

#include "core/server.h"
#include "game/characters/character_kind.h"
#include "game/items/item_data.h"
#include "game/actions/action.h"
#include "core/entity.h"
#include "core/raise_cost.h"
#include "app/game.h"
#include "app/game_log.h"
#include "game/effects/effect_kind.h"
#include "game/skills/skill_driver.h"
#include "game/stat.h"

void Character::recompute() const
{
    Character c = *this;
    int n, m, oldlight, z, sublight = 0;
    int hp = 0, end = 0, mana = 0, weapon = 0, armor = 0, light = 0, gethit = 0, infra = 0;
    int attrib[MAXATTRIB];
    int skill[MAXSKILL];
    unsigned long long prof;

    prof = game().profiler.start();

    c->flags &= ~(CF_NOHPREG | CF_NOENDREG | CF_NOMANAREG);
    c->sprite_override = 0;

    m = XY2M(c->x, c->y);

    if (Tile(m).has(MF_NOMAGIC) && !Character(nr()).wears(IT_SUN_AMULET) &&
        !Character(nr()).wears(IT_BLACKSUN_AMULET)) {
        if (!c.has(CF_NOMAGIC)) {
            c->flags |= CF_NOMAGIC;
            Character(nr()).remove_spells();
            log(0, "You feel your magic fail.\n");
        }
    } else {
        if (c.has(CF_NOMAGIC)) {
            c->flags &= ~CF_NOMAGIC;
            update();
            log(0, "You feel your magic return.\n");
        }
    }

    oldlight = c->light;

    for (n = 0; n < MAXATTRIB; n++) {
        c->attrib[n][ST_DYNAMIC] = 0;
        attrib[n] = 0;
    }

    c->hp[ST_DYNAMIC] = 0;
    hp = 0;
    c->end[ST_DYNAMIC] = 0;
    end = 0;
    c->mana[ST_DYNAMIC] = 0;
    mana = 0;

    for (n = 0; n < MAXSKILL; n++) {
        c->skill[n][ST_DYNAMIC] = 0;
        skill[n] = 0;
    }

    c->armor = 0;
    armor = 0;
    c->weapon = 0;
    weapon = 0;
    c->gethit_dam = 0;
    gethit = 0;
    c->stunned = 0;
    c->light = 0;
    light = 0;

    for (n = 0; n < MAXWORN; n++) {
        if (!c->worn[n]) {
            continue;
        }
        m = c->worn[n];
        Item it(m);

        if (!c.has(CF_NOMAGIC)) {
            for (z = 0; z < MAXATTRIB; z++) {
                if (it->active) {
                    attrib[z] += it->attrib[z][IB_ACTIVE];
                } else {
                    attrib[z] += it->attrib[z][IB_WORN];
                }
            }

            if (it->active) {
                hp += it->hp[IB_ACTIVE];
            } else {
                hp += it->hp[IB_WORN];
            }

            if (it->active) {
                end += it->end[IB_ACTIVE];
            } else {
                end += it->end[IB_WORN];
            }

            if (it->active) {
                mana += it->mana[IB_ACTIVE];
            } else {
                mana += it->mana[IB_WORN];
            }

            for (z = 0; z < MAXSKILL; z++) {
                if (it->active) {
                    skill[z] += it->skill[z][IB_ACTIVE];
                } else {
                    skill[z] += it->skill[z][IB_WORN];
                }
            }
        }

        if (it->active) {
            armor += it->armor[1];
            gethit += it->gethit_dam[1];
            if (it->weapon[1] > weapon) {
                weapon = it->weapon[1];
            }
            if (it->light[1] > light) {
                light = it->light[1];
            } else if (it->light[1] < 0) {
                sublight -= it->light[1];
            }
        } else {
            armor += it->armor[0];
            gethit += it->gethit_dam[0];
            if (it->weapon[0] > weapon) {
                weapon = it->weapon[0];
            }
            if (it->light[0] > light) {
                light = it->light[0];
            } else if (it->light[0] < 0) {
                sublight -= it->light[0];
            }
        }
    }

    armor += c->armor_bonus;
    weapon += c->weapon_bonus;
    gethit += c->gethit_bonus;
    light += c->light_bonus;

    if (!c.has(CF_NOMAGIC)) {
        for (n = 0; n < MAXSPELL; n++) {
            if (!c->spell[n]) {
                continue;
            }
            m = c->spell[n];
            Item it(m);

            for (z = 0; z < MAXATTRIB; z++) {
                attrib[z] += it->attrib[z][IB_ACTIVE];
            }

            hp += it->hp[IB_ACTIVE];
            end += it->end[IB_ACTIVE];
            mana += it->mana[IB_ACTIVE];

            for (z = 0; z < MAXSKILL; z++) {
                skill[z] += it->skill[z][IB_ACTIVE];
            }

            armor += it->armor[1];
            weapon += it->weapon[1];
            if (it->light[1] > light) {
                light = it->light[1];
            } else if (it->light[1] < 0) {
                sublight -= it->light[1];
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
                infra |= 1;
            }
            if (it->temp == IT_INFRA_RED) {
                infra |= 2;
            }
            if (it->temp == IT_INFRA_BLUE) {
                infra |= 4;
            }
            if (it->temp == IT_INFRA_BROWN) {
                infra |= 8;
            }
        }
    }

    for (z = 0; z < MAXATTRIB; z++) {
        attrib[z] = (int)c->attrib[z][ST_BARE] + (int)c->attrib[z][ST_PRESET] + attrib[z];
        if (attrib[z] < 1) {
            attrib[z] = 1;
        }
        if (attrib[z] > 250) {
            attrib[z] = 250;
        }
        c->attrib[z][ST_TOTAL] = attrib[z];
    }

    hp = (int)c->hp[ST_BARE] + (int)c->hp[ST_PRESET] + hp;
    if (hp < 10) {
        hp = 10;
    }
    if (hp > 999) {
        hp = 999;
    }
    c->hp[ST_TOTAL] = hp;

    end = (int)c->end[ST_BARE] + (int)c->end[ST_PRESET] + end;
    if (end < 10) {
        end = 10;
    }
    if (end > 999) {
        end = 999;
    }
    c->end[ST_TOTAL] = end;

    mana = (int)c->mana[ST_BARE] + (int)c->mana[ST_PRESET] + mana;
    if (mana < 10) {
        mana = 10;
    }
    if (mana > 999) {
        mana = 999;
    }
    c->mana[ST_TOTAL] = mana;

    if (c.is_player()) {
        if (infra == 15 && !c.has(CF_INFRARED)) {
            c->flags |= CF_INFRARED;
            log(0, "You can see in the dark!\n");
        }
        if (infra != 15 && c.has(CF_INFRARED) && !c.is_god()) {
            c->flags &= ~CF_INFRARED;
            log(0, "You can no longer see in the dark!\n");
        }
    }

    for (z = 0; z < MAXSKILL; z++) {
        skill[z] = (int)c->skill[z][ST_BARE] + (int)c->skill[z][ST_PRESET] + skill[z];

        skill[z] += ((int)c->attrib[skilltab[z].attrib[0]][ST_TOTAL] + (int)c->attrib[skilltab[z].attrib[1]][ST_TOTAL] +
                     (int)c->attrib[skilltab[z].attrib[2]][ST_TOTAL]) /
                    5;

        if (skill[z] < 1) {
            skill[z] = 1;
        }
        if (skill[z] > 250) {
            skill[z] = 250;
        }
        c->skill[z][ST_TOTAL] = skill[z];
    }

    if (armor < 0) {
        armor = 0;
    }
    if (armor > 250) {
        armor = 250;
    }
    c->armor = armor;

    if (weapon < 0) {
        weapon = 0;
    }
    if (weapon > 250) {
        weapon = 250;
    }
    c->weapon = weapon;

    if (gethit < 0) {
        gethit = 0;
    }
    if (gethit > 250) {
        gethit = 250;
    }
    c->gethit_dam = gethit;

    light -= sublight;
    if (light < 0) {
        light = 0;
    }
    if (light > 250) {
        light = 250;
    }
    c->light = light;

    n = 10;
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

    c->speed = 20 - n;

    if (c->speed < 0) {
        c->speed = 0;
    }
    if (c->speed > 19) {
        c->speed = 19;
    }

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
    return AttribStat(a).raise(*this);
}

bool Played::raise_hp() const
{
    return HpStat().raise(*this);
}

bool Player::lower_hp() const
{
    return HpStat().lower(*this);
}

bool Player::lower_mana() const
{
    return ManaStat().lower(*this);
}

bool Played::raise_end() const
{
    return EndStat().raise(*this);
}

bool Played::raise_mana() const
{
    return ManaStat().raise(*this);
}

bool Played::raise_skill(int sk) const
{
    return SkillStat(sk).raise(*this);
}
