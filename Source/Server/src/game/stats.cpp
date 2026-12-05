/*
 * A character's values: recomputed from its base values, worn items and
 * spells (recompute), regenerated and used up every tick (regenerate), and
 * raised with experience points or lowered on death (raise_*, lower_*;
 * the costs are core/raise_cost.h). Declared in core/entity/character.h.
 */
#include <stdio.h>

#include "core/server.h"
#include "game/items/item_data.h"
#include "game/action.h"
#include "core/entity.h"
#include "core/raise_cost.h"
#include "app/game.h"
#include "app/game_log.h"
#include "game/effect_kind.h"
#include "game/skills/skill_driver.h"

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

            if (it->temp == SK_STUN || it->temp == SK_WARCRY2) {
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

// note: this calculates ALL normal endurance/hp changes.
//       further, it is called ONLY from tick()
void Character::regenerate() const
{
    Character c = *this;
    int in, nohp = 0, noend = 0, nomana = 0, old, hp = 0, mana = 0, uwater = 0, gothp = 0;
    int moonmult = 20;
    unsigned long long prof;

    // !!!!!        if ((c->flags&CF_STONED) && !(c->flags&CF_PLAYER)) c->flags&=~CF_STONED;

    if (c.has(CF_STONED)) {
        return;
    }

    prof = game().profiler.start();

    if (((globals()->flags & GF_MAYHEM) || globals()->newmoon) && c.is_player()) {
        moonmult = 10;
    }
    if (globals()->fullmoon && c.is_player()) {
        moonmult = 40;
    }

    if (c.has(CF_NOHPREG)) {
        nohp = 1;
    }
    if (c.has(CF_NOENDREG)) {
        noend = 1;
    }
    if (c.has(CF_NOMANAREG)) {
        nomana = 1;
    }

    if (Tile::at(c->x, c->y).has(MF_UWATER)) {
        uwater = 1;
    }

    if (!c->stunned) {
        switch (ch_base_status(c->status)) {
        case 0:
        case 1:
        case 2:
        case 3:
        case 4:
        case 5:
        case 6:
        case 7:
            if (!noend) {
                c->a_end += moonmult * 4;

                if (!noend && c->skill[SK_REST][ST_BARE]) {
                    c->a_end += c->skill[SK_REST][ST_TOTAL] * moonmult / 30;
                }
            }

            if (!nohp) {
                hp = 1;

                c->a_hp += moonmult * 2;
                gothp += moonmult;

                if (c->skill[SK_REGEN][ST_BARE]) {
                    c->a_hp += c->skill[SK_REGEN][ST_TOTAL] * moonmult / 30;
                    gothp += c->skill[SK_REGEN][ST_TOTAL] * moonmult / 30;
                }
            }

            if (!nomana && c->skill[SK_MEDIT][ST_BARE]) {
                mana = 1;
                c->a_mana += moonmult;
                c->a_mana += c->skill[SK_MEDIT][ST_TOTAL] * moonmult / 30;
            }
            break;

        case 16:
        case 24:
        case 32:
        case 40:
        case 48:
        case 60:
        case 72:
        case 84:
        case 96:
        case 100:
        case 104:
        case 108:
        case 112:
        case 116:
        case 120:
        case 124:
        case 128:
        case 132:
        case 136:
        case 140:
        case 144:
        case 148:
        case 152:
            if (c->mode == 2) {
                c->a_end -= 25;
            } else if (c->mode == 0) {
                if (!noend) {
                    c->a_end += 25;
                }
            }
            break;

        case 160:
        case 168:
        case 176:
        case 184:
            if (c->status2 == ACT_ATTACK || c->status2 == ACT_ATTACK_SURROUND ||
                c->status2 == ACT_ATTACK_OTHER) // attack
            {
                if (c->mode == 1) {
                    c->a_end -= 12;
                } else if (c->mode == 2) {
                    c->a_end -= 50;
                }
            } else // misc
            {
                if (c->mode == 2) {
                    c->a_end -= 25;
                } else if (c->mode == 0) {
                    if (!noend) {
                        c->a_end += 25;
                    }
                }
            }
            break;
        default:
            fprintf(stderr, "do_regenerate(): unknown ch_base_status %d.\n", ch_base_status(c->status));
            break;
        }
    }

    if (c.has(CF_UNDEAD)) {
        c->a_hp += 650;
        hp = 1;
        gothp += 650;
    }

    if ((in = c->worn[WN_NECK]) && Item(in)->temp == IT_ANKHAMULET) // amulet of ankh
    {
        if (c->skill[SK_REGEN][ST_BARE]) {
            c->a_hp += c->skill[SK_REGEN][ST_TOTAL] * moonmult / 60;
        }
        if (c->skill[SK_REST][ST_BARE]) {
            c->a_end += c->skill[SK_REST][ST_TOTAL] * moonmult / 60;
        }
        if (c->skill[SK_MEDIT][ST_BARE]) {
            c->a_mana += c->skill[SK_MEDIT][ST_TOTAL] * moonmult / 60;
        }
    }

    // force to sane values
    if (c->a_hp > to_milli(c->hp[ST_TOTAL])) {
        c->a_hp = to_milli(c->hp[ST_TOTAL]);
    }
    if (c->a_end > to_milli(c->end[ST_TOTAL])) {
        c->a_end = to_milli(c->end[ST_TOTAL]);
    }
    if (c->a_mana > to_milli(c->mana[ST_TOTAL])) {
        c->a_mana = to_milli(c->mana[ST_TOTAL]);
    }

    if (hp && c->a_hp < c->hp[ST_TOTAL] * 900) {
        c->data[CHD_AWAKE] = minutes(1);
    }
    if (mana && c->a_mana < c->mana[ST_TOTAL] * 900) {
        c->data[CHD_AWAKE] = minutes(1);
    }

    if (c->a_end < 1500 && c->mode != 0) {
        c->mode = 0;
        update();
        log(0, "You're exhausted.\n");
    }

    if (c->escape_timer > 0) {
        c->escape_timer--;
    }

    // spell effects
    for (auto [slot, it] : c.spells()) {
        //                      c->data[CHD_AWAKE]=TICKS*60;
        if (it->flags & IF_PERMSPELL) {
            if (it->hp[IB_WORN] != -1) {
                c->a_hp += it->hp[IB_WORN];
            }
            if (it->end[IB_WORN] != -1) {
                c->a_end += it->end[IB_WORN];
            }
            if (it->mana[IB_WORN] != -1) {
                c->a_mana += it->mana[IB_WORN];
            }
            if (c->a_hp < 500) {
                chlog(nr(), "killed by spell: %s", it->name);
                log(0, "The %s killed you!\n", it->name);
                game().map.area_log(c, Character(), c->x, c->y, 0, "The %s killed %s.\n", it->name, c->reference);
                die(Character());
                return;
            }
            if (c->a_end < 500) {
                c->a_end = 500;
                it->active = 0;
                chlog(nr(), "%s ran out due to lack of endurance", it->name);
            }
            if (c->a_mana < 500) {
                c->a_mana = 500;
                it->active = 0;
                chlog(nr(), "%s ran out due to lack of mana", it->name);
            }
        } else {
            it->active--;
            if (it->active == seconds(30)) {
                if (c.has(CF_PLAYER | CF_USURP)) {
                    log(0, "%s is about to run out.\n", it->name);
                } else {
                    int co;

                    if (c->temp == CT_COMPANION && (co = c->data[CHD_MASTER]) &&
                        (Character(co).sane() && Character(co).is_player()) &&
                        (it->temp == SK_BLESS || it->temp == SK_PROTECT || it->temp == SK_ENHANCE)) {
                        Character(nr()).speak("My spell %s is running out, %s.", it->name, Character(co)->name);
                    }
                }
            }
        }

        if (it->temp == IT_BLUEPILL) {
            uwater = 0;
        }

        if (it->temp == SK_MSHIELD) {
            old = it->armor[1];
            it->armor[1] = it->active / 1024 + 1;
            it->power = it->active / 256;
            if (old != it->armor[1]) {
                update();
            }
        }

        if (!it->active) {
            if (it->temp == SK_RECALL && c->used == USE_ACTIVE) {
                int xo, yo;

                xo = c->x;
                yo = c->y;

                if (Character(nr()).transfer_to(RecallData(it).x(), RecallData(it).y())) {
                    if (!c.is_invisible()) {
                        fx_add_effect(FX_TELEPORTMIST, 0, xo, yo, 0);
                        c.show_effect(FX_TELEPORTMIST);
                    }
                }
                c->status = 0;
                c->attack_cn = 0;
                c->skill_nr = 0;
                c->goto_x = 0;
                c->use_nr = 0;
                c->misc_action = 0;
                c->dir = DX_DOWN;

            } else {
                log(0, "%s ran out.\n", it->name);
            }
            it->used = USE_EMPTY;
            c->spell[slot] = 0;
            update();
        }
    }

    if (uwater && c.is_player()) {
        c->a_hp -= 250 + gothp;
        if (c->a_hp < 500) {
            die(Character());
        }
    }

    // item tear and wear
    if (c->used == USE_ACTIVE && c.is_player()) {
        game().item_ticker.age_carried(*this);
    }

    game().profiler.stop(8, prof);
}

bool Character::raise_attrib(int a) const
{
    Character c = *this;
    int p, v;

    v = c->attrib[a][ST_BARE];

    if (!v || v >= c->attrib[a][ST_MAX]) {
        return false;
    }

    p = RaiseCost::attrib(v, c->attrib[a][ST_DIFFICULTY]);

    if (p > c->points) {
        return false;
    }

    c->points -= p;
    c->attrib[a][ST_BARE]++;

    update();
    return true;
}

bool Character::raise_hp() const
{
    Character c = *this;
    int p, v;

    v = c->hp[ST_BARE];

    if (!v || v >= c->hp[ST_MAX]) {
        return false;
    }

    p = RaiseCost::hp(v, c->hp[ST_DIFFICULTY]);
    if (p > c->points) {
        return false;
    }

    c->points -= p;
    c->hp[ST_BARE]++;

    update();
    return true;
}

bool Character::lower_hp() const
{
    Character c = *this;
    int p, v;

    if (c->hp[ST_BARE] < 11) {
        return false;
    }

    c->hp[ST_BARE]--;

    v = c->hp[ST_BARE];

    p = RaiseCost::hp(v, c->hp[ST_DIFFICULTY]);

    c->points_tot -= p;

    update();
    return true;
}

bool Character::lower_mana() const
{
    Character c = *this;
    int p, v;

    if (c->mana[ST_BARE] < 11) {
        return false;
    }

    c->mana[ST_BARE]--;

    v = c->mana[ST_BARE];

    p = RaiseCost::mana(v, c->mana[ST_DIFFICULTY]);

    c->points_tot -= p;

    update();
    return true;
}

bool Character::raise_end() const
{
    Character c = *this;
    int p, v;

    v = c->end[ST_BARE];

    if (!v || v >= c->end[ST_MAX]) {
        return false;
    }

    p = RaiseCost::end(v, c->end[ST_DIFFICULTY]);
    if (p > c->points) {
        return false;
    }

    c->points -= p;
    c->end[ST_BARE]++;

    update();
    return true;
}

bool Character::raise_mana() const
{
    Character c = *this;
    int p, v;

    v = c->mana[ST_BARE];

    if (!v || v >= c->mana[ST_MAX]) {
        return false;
    }

    p = RaiseCost::mana(v, c->mana[ST_DIFFICULTY]);
    if (p > c->points) {
        return false;
    }

    c->points -= p;
    c->mana[ST_BARE]++;

    update();
    return true;
}

bool Character::raise_skill(int sk) const
{
    Character c = *this;
    int p, v;

    v = c->skill[sk][ST_BARE];

    if (!v || v >= c->skill[sk][ST_MAX]) {
        return false;
    }

    p = RaiseCost::skill(v, c->skill[sk][ST_DIFFICULTY]);

    if (p > c->points) {
        return false;
    }

    c->points -= p;
    c->skill[sk][ST_BARE]++;

    update();
    return true;
}
