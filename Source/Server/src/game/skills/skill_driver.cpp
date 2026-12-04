/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

 **************************************************************************/

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

#include "core/server.h"
#include "core/raise_cost.h"
#include "game/skills/ability.h"
#include "app/game.h"
#include "app/game_log.h"
#include "game/effect_kind.h"
#include "game/skills/skill_driver.h"

namespace {

/* the abilities that can be used (the table at the end of this file) */
class LightSpell final : public Spell {
  public:
    void use(Character c) const override;
    int cast(Character c, Character target, int power) const override;
};

class ProtectSpell final : public Spell {
  public:
    void use(Character c) const override;
    int cast(Character c, Character target, int power) const override;
};

class EnhanceSpell final : public Spell {
  public:
    void use(Character c) const override;
    int cast(Character c, Character target, int power) const override;
};

class BlessSpell final : public Spell {
  public:
    void use(Character c) const override;
    int cast(Character c, Character target, int power) const override;
};

class CurseSpell final : public Spell {
  public:
    void use(Character c) const override;
    int cast(Character c, Character target, int power) const override;
};

class IdentifySpell final : public Spell {
  public:
    void use(Character c) const override;
};

class BlastSpell final : public Spell {
  public:
    void use(Character c) const override;
};

class RepairSkill final : public Skill {
  public:
    void use(Character c) const override;
};

class RecallSpell final : public Spell {
  public:
    void use(Character c) const override;
};

class StunSpell final : public Spell {
  public:
    void use(Character c) const override;
    int cast(Character c, Character target, int power) const override;
};

class DispelSpell final : public Spell {
  public:
    void use(Character c) const override;
};

class WimpySpell final : public Spell {
  public:
    void use(Character c) const override;
};

class HealSpell final : public Spell {
  public:
    void use(Character c) const override;
    int cast(Character c, Character target, int power) const override;
};

class GhostSpell final : public Spell {
  public:
    void use(Character c) const override;
};

class MagicShieldSpell final : public Spell {
  public:
    void use(Character c) const override;
    int cast(Character c, Character target, int power) const override;
};

class WarcrySkill final : public Skill {
  public:
    void use(Character c) const override;

  private:
    /* the warcry on target: 1 = it was frightened */
    int frighten(Character c, Character target, int power) const;
};

} // namespace

int Character::player_or_ghost(Character co) const
{
    Character cn = *this;
    if (!cn.is_player()) {
        return 1;
    }
    if (co.is_player()) {
        return 1;
    }
    if (co->data[CHD_MASTER] == cn.nr()) {
        return 1;
    }

    return 0;
}

static int spellcost(Character cn, int cost)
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

static int chance(Character cn, int d20)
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

static int spell_race_mod(int power, int kindred)
{
    double mod;

    if (kindred & KIN_ARCHHARAKIM) {
        mod = 1.05;
    } else if (kindred & KIN_ARCHTEMPLAR) {
        mod = 0.95;
    } else if (kindred & KIN_SORCERER) {
        mod = 1.10;
    } else if (kindred & KIN_WARRIOR) {
        mod = 1.10;
    } else if (kindred & KIN_SEYAN_DU) {
        mod = 0.95;
    } else if (kindred & KIN_HARAKIM) {
        mod = 1.00;
    } else if (kindred & KIN_MERCENARY) {
        mod = 1.05;
    } else if (kindred & KIN_TEMPLAR) {
        mod = 0.90;
    } else {
        mod = 1.00;
    }

    if (globals()->newmoon) {
        mod -= 0.15;
    }
    if (globals()->fullmoon) {
        mod += 0.15;
    }

    return (int)(power * mod);
}

int Character::add_spell(Item in) const
{
    Character cn = *this;
    int n, in2, weak = 999, weakest = 99;
    int m;

    m = XY2M(cn->x, cn->y);
    if (Tile(m)->flags & CF_NOMAGIC) {
        return 0;
    }

    // overwrite spells if same spell is cast twice and the new spell is more powerfull
    for (n = 0; n < MAXSPELL; n++) {
        if ((in2 = cn->spell[n]) != 0) {
            if (Item(in2)->temp == in->temp) {
                if (in->power < Item(in2)->power && Item(in2)->active > TICKS * 60) {
                    in->used = USE_EMPTY;
                    return 0;
                }
                Item(in2)->used = USE_EMPTY;
                break;
            }
        }
    }

    if (n == 20) {
        for (n = 0; n < MAXSPELL; n++) {
            if (!(in2 = cn->spell[n])) {
                break;
            }
            if (Item(in2)->power < (unsigned int)weak) {
                weak = Item(in2)->power;
                weakest = n;
            }
        }
        if (n == 20) // overwrite weakest spell if it is weaker than the new spell
        {
            if (weak < 999 && (unsigned int)weak < in->power) {
                n = weakest;
                if ((in2 = cn->spell[n]) != 0) {
                    Item(in2)->used = USE_EMPTY;
                }
            } else {
                in->used = USE_EMPTY;
                return 0;
            }
        }
    }

    cn->spell[n] = in.nr();
    in->carried = cn.nr();

    cn.update();

    return 1;
}

static int is_exhausted(Character cn)
{
    int n, in;

    for (n = 0; n < MAXSPELL; n++) {
        if ((in = cn->spell[n]) != 0 && Item(in)->temp == SK_BLAST) {
            break;
        }
    }
    if (n < MAXSPELL) {
        cn.log(0, "You are still exhausted from your last spell!\n");
        return 1;
    }
    return 0;
}

static void add_exhaust(Character cn, int len)
{
    Item spell_item = Item::create(IT_BLANK);
    if (!spell_item) {
        xlog("god_create_item failed in add_exhaust");
        return;
    }

    strcpy(Item(spell_item.nr())->name, "Spell Exhaustion");
    Item(spell_item.nr())->flags |= IF_SPELL;
    Item(spell_item.nr())->sprite[1] = 97;
    Item(spell_item.nr())->duration = Item(spell_item.nr())->active = len;
    Item(spell_item.nr())->temp = SK_BLAST;
    Item(spell_item.nr())->power = 255;

    Character(cn).add_spell(spell_item);
}

void Character::spell_from_item(Item in2) const
{
    Character cn = *this;
    int n;

    if (cn.has(CF_NOMAGIC)) {
        cn.log(0, "The magic didn't work! Must be external influences.\n");
        return;
    }

    Item spell_item = Item::create(IT_BLANK);
    if (!spell_item) {
        xlog("god_create_item failed in skill_from_item");
        return;
    }

    strcpy(Item(spell_item.nr())->name, in2->name);
    Item(spell_item.nr())->flags |= IF_SPELL;

    Item(spell_item.nr())->armor[1] = in2->armor[1];
    Item(spell_item.nr())->weapon[1] = in2->weapon[1];

    Item(spell_item.nr())->hp[IB_ACTIVE] = in2->hp[IB_ACTIVE];
    Item(spell_item.nr())->end[IB_ACTIVE] = in2->end[IB_ACTIVE];
    Item(spell_item.nr())->mana[IB_ACTIVE] = in2->mana[IB_ACTIVE];
    Item(spell_item.nr())->sprite_override = in2->sprite_override;

    for (n = 0; n < MAXATTRIB; n++) {
        Item(spell_item.nr())->attrib[n][IB_ACTIVE] = in2->attrib[n][IB_ACTIVE];
    }
    for (n = 0; n < MAXSKILL; n++) {
        Item(spell_item.nr())->skill[n][IB_ACTIVE] = in2->skill[n][IB_ACTIVE];
    }

    if (in2->data[IDD_WEAPON_SPELLSPRITE]) {
        Item(spell_item.nr())->sprite[1] = in2->data[IDD_WEAPON_SPELLSPRITE];
    } else {
        Item(spell_item.nr())->sprite[1] = 93;
    }
    Item(spell_item.nr())->duration = Item(spell_item.nr())->active = in2->duration;
    if (in2->data[IDD_WEAPON_SPELLTEMP]) {
        Item(spell_item.nr())->temp = in2->data[IDD_WEAPON_SPELLTEMP];
    } else {
        Item(spell_item.nr())->temp = 101;
    }
    Item(spell_item.nr())->power = in2->power;

    if (!cn.add_spell(spell_item)) {
        cn.log(1, "Magical interference neutralised the %s's effect.\n", Item(spell_item.nr())->name);
        return;
    }
    cn.log(1, "You feel changed.\n");

    cn.play_sound(cn->sound + 1, -150, 0);
}

int LightSpell::cast(Character c, Character target, int power) const
{
    Item spell_item = Item::create(IT_BLANK);
    if (!spell_item) {
        xlog("god_create_item failed in skill_light");
        return 0;
    }

    power = spell_race_mod(power, c->kindred);
    strcpy(spell_item->name, "Light");
    spell_item->flags |= IF_SPELL;
    spell_item->light[1] = min(250, power * 4);
    spell_item->sprite[1] = 85;
    spell_item->duration = spell_item->active = 18 * 60 * 30;
    spell_item->temp = SK_LIGHT;
    spell_item->power = power;

    if (c != target) {
        if (!target.add_spell(spell_item)) {
            c.log(1, "Magical interference neutralised the %s's effect.\n", spell_item->name);
            return 0;
        }
        if (target->skill[SK_SENSE][ST_TOTAL] + 10 > power) {
            target.log(1, "%s cast light on you.\n", c->reference);
        } else {
            target.log(1, "You start to emit light.\n");
        }
        game().map.area_log(target, Character(), target->x, target->y, 2, "%s starts to emit light.\n", target->name);
        target.play_sound(c->sound + 1, -150, 0);
        c.play_sound(c->sound + 1, -150, 0);
        chlog(c.nr(), "Cast Light on %s", target->name);
        fx_add_effect(FX_GOODMAGIC, 0, target->x, target->y, 0);
    } else {
        if (!c.add_spell(spell_item)) {
            c.log(1, "Magical interference neutralised the %s's effect.\n", spell_item->name);
            return 0;
        }
        c.log(1, "You start to emit light.\n");
        c.play_sound(c->sound + 1, -150, 0);
        if (c.is_player()) {
            chlog(c.nr(), "Cast Light");
        }
        fx_add_effect(FX_GOODMAGIC, 0, c->x, c->y, 0);
    }

    fx_add_effect(FX_CASTERMAGIC, 0, c->x, c->y, 0);

    return 1;
}

void LightSpell::use(Character c) const
{
    if (c.is_player()) {
        c->data[CHD_SAYCOUNT] += CNTSAY;
        if (c.data(CHD_SAYCOUNT) > MAXSAY) {
            c.log(0, "Oops, you're a bit too fast for me!\n");
            return;
        }
    }

    Character target(c->skill_target1);
    if (!target) {
        target = c;
    }

    if (!c.sees(target)) {
        c.log(0, "You cannot see your target.\n");
        return;
    }

    if (is_exhausted(c)) {
        return;
    }

    if (spellcost(c, 5)) {
        return;
    }
    if (chance(c, 18)) {
        if (c != target && target->skill[SK_SENSE][ST_TOTAL] > c->skill[SK_LIGHT][ST_TOTAL] + 5) {
            target.log(1, "%s tried to cast light on you but failed.\n", c->reference);
        }
        return;
    }

    cast(c, target, c->skill[SK_LIGHT][ST_TOTAL]);

    add_exhaust(c, TICKS / 4);
}

static int spellpower(Character cn)
{
    return cn->attrib[AT_AGIL][ST_BARE] + cn->attrib[AT_STREN][ST_BARE] + cn->attrib[AT_INT][ST_BARE] +
           cn->attrib[AT_WILL][ST_BARE] + cn->attrib[AT_BRAVE][ST_BARE];
}

int ProtectSpell::cast(Character c, Character target, int power) const
{
    int tmp;

    Item spell_item = Item::create(IT_BLANK);
    if (!spell_item) {
        xlog("god_create_item failed in skill_protect");
        return 0;
    }

    if (power > (tmp = spellpower(target))) {
        if (c != target) {
            c.log(1, "Seeing that %s is not powerful enough for your spell, you reduced its strength.\n",
                  target->reference);
        } else {
            c.log(1, "You are not powerful enough to use the full strength of this spell.\n");
        }
        power = tmp;
    }

    power = spell_race_mod(power, c->kindred);
    strcpy(spell_item->name, "Protection");
    spell_item->flags |= IF_SPELL;
    spell_item->armor[1] = power / 4 + 4;
    spell_item->sprite[1] = 86;
    spell_item->duration = spell_item->active = 18 * 60 * 10;
    spell_item->temp = SK_PROTECT;
    spell_item->power = power;

    if (c != target) {
        if (!target.add_spell(spell_item)) {
            c.log(1, "Magical interference neutralised the %s's effect.\n", spell_item->name);
            return 0;
        }
        if (target->skill[SK_SENSE][ST_TOTAL] + 10 > power) {
            target.log(1, "%s cast protect on you.\n", c->reference);
        } else {
            target.log(0, "You feel protected.\n");
        }
        c.log(1, "%s is now protected.\n", target->name);
        target.play_sound(c->sound + 1, -150, 0);
        c.play_sound(c->sound + 1, -150, 0);
        chlog(c.nr(), "Cast Protect on %s", target->name);
        fx_add_effect(FX_GOODMAGIC, 0, target->x, target->y, 0);
    } else {
        if (!c.add_spell(spell_item)) {
            c.log(1, "Magical interference neutralised the %s's effect.\n", spell_item->name);
            return 0;
        }
        c.log(1, "You feel protected.\n");
        c.play_sound(c->sound + 1, -150, 0);
        if (c.is_player()) {
            chlog(c.nr(), "Cast Protect");
        }
        fx_add_effect(FX_GOODMAGIC, 0, c->x, c->y, 0);
    }

    fx_add_effect(FX_CASTERMAGIC, 0, c->x, c->y, 0);

    return 1;
}

void ProtectSpell::use(Character c) const
{
    if (!c->skill[SK_PROTECT][ST_TOTAL]) {
        return;
    }

    Character target(c->skill_target1);
    if (!target) {
        target = c;
    }

    if (!c.sees(target)) {
        c.log(0, "You cannot see your target.\n");
        return;
    }

    if (is_exhausted(c)) {
        return;
    }

    if (!c.player_or_ghost(target)) {
        c.log(0, "Changed target of spell from %s to %s.\n", target->name, c->name);
        target = c;
    }

    if (spellcost(c, 15)) {
        return;
    }
    if (chance(c, 18)) {
        if (c != target && target->skill[SK_SENSE][ST_TOTAL] > c->skill[SK_PROTECT][ST_TOTAL] + 5) {
            target.log(1, "%s tried to cast protect on you but failed.\n", c->reference);
        }
        return;
    }

    cast(c, target, c->skill[SK_PROTECT][ST_TOTAL]);

    add_exhaust(c, TICKS / 2);
}

int EnhanceSpell::cast(Character c, Character target, int power) const
{
    int tmp;

    Item spell_item = Item::create(IT_BLANK);
    if (!spell_item) {
        xlog("god_create_item failed in skill_enhance");
        return 0;
    }

    if (power > (tmp = spellpower(target))) {
        if (c != target) {
            c.log(1, "Seeing that %s is not powerful enough for your spell, you reduced its strength.\n",
                  target->reference);
        } else {
            c.log(1, "You are not powerful enough to use the full strength of this spell.\n");
        }
        power = tmp;
    }

    power = spell_race_mod(power, c->kindred);
    strcpy(spell_item->name, "Enhance Weapon");
    spell_item->flags |= IF_SPELL;
    spell_item->weapon[1] = power / 4 + 4;
    spell_item->sprite[1] = 87;
    spell_item->duration = spell_item->active = 18 * 60 * 10;
    spell_item->temp = SK_ENHANCE;
    spell_item->power = power;

    if (c != target) {
        if (!target.add_spell(spell_item)) {
            c.log(1, "Magical interference neutralised the %s's effect.\n", spell_item->name);
            return 0;
        }
        if (target->skill[SK_SENSE][ST_TOTAL] + 10 > power) {
            target.log(1, "%s cast enhance weapon on you.\n", c->reference);
        } else {
            target.log(0, "Your weapon feels stronger.\n");
        }
        c.log(1, "%s's weapon is now stronger.\n", target->name);
        target.play_sound(c->sound + 1, -150, 0);
        c.play_sound(c->sound + 1, -150, 0);
        chlog(c.nr(), "Cast Enhance on %s", target->name);
        fx_add_effect(FX_GOODMAGIC, 0, target->x, target->y, 0);
    } else {
        if (!c.add_spell(spell_item)) {
            c.log(1, "Magical interference neutralised the %s's effect.\n", spell_item->name);
            return 0;
        }
        c.log(1, "Your weapon feels stronger.\n");
        c.play_sound(c->sound + 1, -150, 0);
        if (c.is_player()) {
            chlog(c.nr(), "Cast Enhance");
        }
        fx_add_effect(FX_GOODMAGIC, 0, c->x, c->y, 0);
    }

    fx_add_effect(FX_CASTERMAGIC, 0, c->x, c->y, 0);

    return 1;
}

void EnhanceSpell::use(Character c) const
{
    Character target(c->skill_target1);
    if (!target) {
        target = c;
    }

    if (!c.sees(target)) {
        c.log(0, "You cannot see your target.\n");
        return;
    }

    if (is_exhausted(c)) {
        return;
    }

    if (!c.player_or_ghost(target)) {
        c.log(0, "Changed target of spell from %s to %s.\n", target->name, c->name);
        target = c;
    }

    if (spellcost(c, 15)) {
        return;
    }
    if (chance(c, 18)) {
        if (c != target && target->skill[SK_SENSE][ST_TOTAL] > c->skill[SK_ENHANCE][ST_TOTAL] + 5) {
            target.log(1, "%s tried to cast enhance weapon on you but failed.\n", c->reference);
        }
        return;
    }

    cast(c, target, c->skill[SK_ENHANCE][ST_TOTAL]);

    add_exhaust(c, TICKS / 2);
}

int BlessSpell::cast(Character c, Character target, int power) const
{
    int n, tmp;

    Item spell_item = Item::create(IT_BLANK);
    if (!spell_item) {
        xlog("god_create_item failed in skill_bless");
        return 0;
    }

    if (power > (tmp = spellpower(target))) {
        if (c != target) {
            c.log(1, "Seeing that %s is not powerful enough for your spell, you reduced its strength.\n",
                  target->reference);
        } else {
            c.log(1, "You are not powerful enough to use the full strength of this spell.\n");
        }
        power = tmp;
    }

    power = spell_race_mod(power, c->kindred);
    strcpy(spell_item->name, "Bless");
    spell_item->flags |= IF_SPELL;
    for (n = 0; n < MAXATTRIB; n++) {
        spell_item->attrib[n][IB_ACTIVE] = power / 5 + 3;
    }
    spell_item->sprite[1] = 88;
    spell_item->duration = spell_item->active = 18 * 60 * 10;
    spell_item->temp = SK_BLESS;
    spell_item->power = power;

    if (c != target) {
        if (!target.add_spell(spell_item)) {
            c.log(1, "Magical interference neutralised the %s's effect.\n", spell_item->name);
            return 0;
        }
        if (target->skill[SK_SENSE][ST_TOTAL] + 10 > power) {
            target.log(1, "%s cast bless on you.\n", c->reference);
        } else {
            target.log(0, "You have been blessed.\n");
        }
        c.log(1, "%s was blessed.\n", target->name);
        target.play_sound(c->sound + 1, -150, 0);
        c.play_sound(c->sound + 1, -150, 0);
        chlog(c.nr(), "Cast Bless on %s", target->name);
        fx_add_effect(FX_GOODMAGIC, 0, target->x, target->y, 0);
    } else {
        if (!c.add_spell(spell_item)) {
            c.log(1, "Magical interference neutralised the %s's effect.\n", spell_item->name);
            return 0;
        }
        c.log(1, "You have been blessed.\n");
        c.play_sound(c->sound + 1, -150, 0);
        if (c.is_player()) {
            chlog(c.nr(), "Cast Bless");
        }
        fx_add_effect(FX_GOODMAGIC, 0, c->x, c->y, 0);
    }

    fx_add_effect(FX_CASTERMAGIC, 0, c->x, c->y, 0);

    return 1;
}

void BlessSpell::use(Character c) const
{
    Character target(c->skill_target1);
    if (!target) {
        target = c;
    }

    if (!c.sees(target)) {
        c.log(0, "You cannot see your target.\n");
        return;
    }

    if (is_exhausted(c)) {
        return;
    }

    if (!c.player_or_ghost(target)) {
        c.log(0, "Changed target of spell from %s to %s.\n", target->name, c->name);
        target = c;
    }

    if (spellcost(c, 35)) {
        return;
    }
    if (chance(c, 18)) {
        if (c != target && target->skill[SK_SENSE][ST_TOTAL] > c->skill[SK_BLESS][ST_TOTAL] + 5) {
            target.log(1, "%s tried to cast bless on you but failed.\n", c->reference);
        }
        return;
    }

    cast(c, target, c->skill[SK_BLESS][ST_TOTAL]);

    add_exhaust(c, TICKS);
}

void WimpySpell::use(Character c) const
{
    int n;

    for (n = 0; n < MAXSPELL; n++) {
        if (Item sp = Item((int)c->spell[n])) {
            if (sp->temp == SK_WIMPY) {
                c.log(1, "Guardian Angel no longer active.\n");
                sp->used = USE_EMPTY;
                c->spell[n] = 0;
                c.update();
                chlog(c.nr(), "Removed Wimp");

                return;
            }
        }
    }

    if (c->a_end < 20000) {
        c.log(0, "You're too exhausted to call on your Guardian Angel.\n");
        return;
    }

    c->a_end -= 20000;

    Item angel = Item::create(IT_BLANK);
    if (!angel) {
        xlog("god_create_item failed in skill_wimp");
        return;
    }

    strcpy(angel->name, "Guardian Angel");
    angel->flags |= IF_SPELL | IF_PERMSPELL;
    angel->hp[IB_WORN] = -1;
    angel->end[IB_WORN] = -1;
    angel->mana[IB_WORN] = -1;
    angel->sprite[1] = 94;
    angel->duration = angel->active = 18 * 60 * 60 * 2;
    angel->temp = SK_WIMPY;
    angel->power = c->skill[SK_WIMPY][ST_TOTAL];

    if (!c.add_spell(angel)) {
        c.log(1, "Magical interference neutralised the %s's effect.\n", angel->name);
        return;
    }
    c.log(1, "Guardian Angel active!\n");
    c.play_sound(c->sound + 1, -150, 0);
    chlog(c.nr(), "Cast Wimp");

    fx_add_effect(FX_CASTERMAGIC, 0, c->x, c->y, 0);
    fx_add_effect(FX_GOODMAGIC, 0, c->x, c->y, 0);

    //      Character(cn)->errno=ERR_SUCCESS;
}

int MagicShieldSpell::cast(Character c, Character target, int power) const
{
    Item spell_item = Item::create(IT_BLANK);
    if (!spell_item) {
        xlog("god_create_item failed in skill_mshield");
        return 0;
    }

    strcpy(spell_item->name, "Magic Shield");
    spell_item->flags |= IF_SPELL;
    spell_item->sprite[1] = 95;
    //Item(in)->duration=Item(in)->active=spell_race_mod(Character(cn)->skill[SK_MSHIELD][5]*256,Character(cn)->kindred);
    spell_item->duration = spell_item->active = spell_race_mod(power * 256, c->kindred);
    spell_item->armor[1] = spell_item->active / 1024 + 1;
    spell_item->temp = SK_MSHIELD;
    spell_item->power = spell_item->active / 256;

    if (c != target) {
        if (!target.add_spell(spell_item)) {
            c.log(1, "Magical interference neutralised the %s's effect.\n", spell_item->name);
            return 0;
        }
        if (target->skill[SK_SENSE][ST_TOTAL] + 10 > power) {
            target.log(1, "%s cast magic shield on you.\n", c->reference);
        } else {
            target.log(0, "Magic Shield active!\n");
        }
        c.log(1, "%s's Magic Shield activated.\n", target->name);
        target.play_sound(c->sound + 1, -150, 0);
        c.play_sound(c->sound + 1, -150, 0);
        chlog(c.nr(), "Cast Magic Shield on %s", target->name);
        fx_add_effect(FX_GOODMAGIC, 0, target->x, target->y, 0);
    } else {
        if (!c.add_spell(spell_item)) {
            c.log(1, "Magical interference neutralised the %s's effect.\n", spell_item->name);
            return 0;
        }
        c.log(1, "Magic Shield active!\n");
        c.play_sound(c->sound + 1, -150, 0);
        if (c.is_player()) {
            chlog(c.nr(), "Cast Magic Shield");
        }
        fx_add_effect(FX_GOODMAGIC, 0, c->x, c->y, 0);
    }

    fx_add_effect(FX_CASTERMAGIC, 0, c->x, c->y, 0);

    return 1;
}

void MagicShieldSpell::use(Character c) const
{
    if (is_exhausted(c)) {
        return;
    }

    if (spellcost(c, 25)) {
        return;
    }
    if (chance(c, 18)) {
        return;
    }

    cast(c, c, c->skill[SK_MSHIELD][ST_TOTAL]);

    add_exhaust(c, TICKS * 3);
}

int HealSpell::cast(Character c, Character target, int power) const
{
    if (c != target) {
        target->a_hp += spell_race_mod(power * 2500, c->kindred);
        if (target->a_hp > target->hp[ST_TOTAL] * 1000) {
            target->a_hp = target->hp[ST_TOTAL] * 1000;
        }
        if (target->skill[SK_SENSE][ST_TOTAL] + 10 > power) {
            target.log(1, "%s cast heal on you.\n", c->reference);
        } else {
            target.log(0, "You have been healed.\n");
        }
        c.log(1, "%s was healed.\n", target->name);
        target.play_sound(c->sound + 1, -150, 0);
        c.play_sound(c->sound + 1, -150, 0);
        chlog(c.nr(), "Cast Heal on %s", target->name);
        fx_add_effect(FX_GOODMAGIC, 0, target->x, target->y, 0);
    } else {
        c->a_hp += power * 2500;
        if (target->a_hp > target->hp[ST_TOTAL] * 1000) {
            target->a_hp = target->hp[ST_TOTAL] * 1000;
        }
        c.log(1, "You have been healed.\n");
        c.play_sound(c->sound + 1, -150, 0);
        if (c.is_player()) {
            chlog(c.nr(), "Cast Heal");
        }
        fx_add_effect(FX_GOODMAGIC, 0, c->x, c->y, 0);
    }

    fx_add_effect(FX_CASTERMAGIC, 0, c->x, c->y, 0);

    return 1;
}

void HealSpell::use(Character c) const
{
    Character target(c->skill_target1);
    if (!target) {
        target = c;
    }

    if (!c.sees(target)) {
        c.log(0, "You cannot see your target.\n");
        return;
    }

    if (is_exhausted(c)) {
        return;
    }

    if (!c.player_or_ghost(target)) {
        c.log(0, "Changed target of spell from %s to %s.\n", target->name, c->name);
        target = c;
    }

    if (spellcost(c, 25)) {
        return;
    }
    if (chance(c, 18)) {
        if (c != target && target->skill[SK_SENSE][ST_TOTAL] > c->skill[SK_HEAL][ST_TOTAL] + 5) {
            target.log(1, "%s tried to cast heal on you but failed.\n", c->reference);
        }
        return;
    }

    cast(c, target, c->skill[SK_HEAL][ST_TOTAL]);

    add_exhaust(c, TICKS * 2);
}

int CurseSpell::cast(Character c, Character target, int power) const
{
    int n;

    if (target.has(CF_IMMORTAL)) {
        return 0;
    }

    Item spell_item = Item::create(IT_BLANK);
    if (!spell_item) {
        xlog("god_create_item failed in spell_curse");
        return 0;
    }

    power = spell_immunity(power, target->skill[SK_IMMUN][ST_TOTAL]);

    power = spell_race_mod(power, c->kindred);
    strcpy(spell_item->name, "Curse");
    spell_item->flags |= IF_SPELL;
    for (n = 0; n < MAXATTRIB; n++) {
        spell_item->attrib[n][IB_ACTIVE] = -(power / 3); //(power/3+10);
    }
    spell_item->sprite[1] = 89;
    spell_item->duration = spell_item->active = 18 * 60 * 2;
    spell_item->temp = SK_CURSE;
    spell_item->power = power;

    if (!target.add_spell(spell_item)) {
        c.log(1, "Magical interference neutralised the %s's effect.\n", spell_item->name);
        return 0;
    }
    if (target->skill[SK_SENSE][ST_TOTAL] + 10 > power) {
        target.log(1, "%s cast curse on you.\n", c->reference);
    } else {
        target.log(0, "You have been cursed.\n");
    }
    c.log(1, "%s was cursed.\n", target->name);
    if (!Character(target.nr()).is_ignoring_spells()) {
        target.notify(NT_GOTHIT, c.nr(), 0, 0, 0);
    }
    c.notify(NT_DIDHIT, target.nr(), 0, 0, 0);
    target.play_sound(c->sound + 7, -150, 0);
    c.play_sound(c->sound + 1, -150, 0);
    chlog(c.nr(), "Cast Curse on %s", target->name);
    fx_add_effect(FX_EVILMAGIC, 0, target->x, target->y, 0);

    return 1;
}

void CurseSpell::use(Character c) const
{
    Character target(c->skill_target1);
    if (target) {
        ;
    } else if (c->attack_cn != 0) {
        target = Character(c->attack_cn);
    } else {
        target = c;
    }

    if (c == target) {
        c.log(0, "You cannot curse yourself!\n");
        return;
    }

    if (!c.sees(target)) {
        c.log(0, "You cannot see your target.\n");
        return;
    }

    /* CS, 000209: Remember PvP attacks */
    c.remember_pvp(target);
    if (is_exhausted(c)) {
        return;
    }

    if (spellcost(c, 35)) {
        return;
    }

    if (!c.may_attack(target, 1)) {
        chlog(c.nr(), "Prevented from attacking %s (%d)", target->name, target.nr());
        return;
    }

    if (c.chance_base(c->skill[SK_CURSE][ST_TOTAL], 10, target->skill[SK_RESIST][ST_TOTAL])) {
        if (c != target && target->skill[SK_SENSE][ST_TOTAL] > c->skill[SK_CURSE][ST_TOTAL] + 5) {
            target.log(0, "%s tried to cast curse on you but failed.\n", c->reference);
            if (!target.is_ignoring_spells()) {
                target.notify(NT_GOTMISS, c.nr(), 0, 0, 0);
            }
        }
        return;
    }

    if (target.has(CF_IMMORTAL)) {
        c.log(0, "You lost your focus.\n");
        return;
    }

    cast(c, target, c->skill[SK_CURSE][ST_TOTAL]);

    /* and those next to the caster who attack it */
    for (int off : {1, -1, MAPX, -MAPX}) {
        Character co = Tile(c.pos() + off).character();
        if (co && co->attack_cn == c.nr() && target != co) {
            if (c->skill[SK_CURSE][ST_TOTAL] + RANDOM(20) > co->skill[SK_RESIST][ST_TOTAL] + RANDOM(20)) {
                cast(c, co, c->skill[SK_CURSE][ST_TOTAL]);
            }
        }
    }

    fx_add_effect(FX_CASTERMAGIC, 0, c->x, c->y, 0);

    add_exhaust(c, TICKS * 4);

    //      Character(cn)->errno=ERR_SUCCESS;
}

int WarcrySkill::frighten(Character c, Character target, int power) const
{
    int n;

    // dont affect good NPCs unless they're a direct target
    if (c->attack_cn != target.nr() && target->alignment == 10000) {
        return 0;
    }

    // dont attack those we may not attack anyway
    if (!c.may_attack(target, 0)) {
        return 0;
    }

    // ignore those whose resistance is greater than our skill
    if (power < target->skill[SK_RESIST][ST_TOTAL]) {
        return 0;
    }

    // ignore those we grouped with
    for (n = 1; n < 10; n++) {
        if (c.data(n) == target.nr()) {
            return 0;
        }
    }

    // ignore the immortals
    if (target.has(CF_IMMORTAL)) {
        return 0;
    }

    if (!target.is_ignoring_spells()) {
        target.notify(NT_GOTHIT, c.nr(), 0, 0, 0);
    }

    Item stun = Item::create(IT_BLANK);
    if (!stun) {
        xlog("god_create_item failed in skill_warcry");
        return 0;
    }

    strcpy(stun->name, "War-Stun");
    stun->flags |= IF_SPELL;
    stun->sprite[1] = 91;
    stun->duration = stun->active = TICKS * 3;
    stun->temp = SK_WARCRY2;
    stun->power = power;

    target.add_spell(stun);

    Item cry = Item::create(IT_BLANK);
    if (!cry) {
        xlog("god_create_item failed in skill_warcry");
        return 0;
    }

    strcpy(cry->name, "Warcry");
    cry->flags |= IF_SPELL;
    for (n = 0; n < MAXATTRIB; n++) {
        cry->attrib[n][IB_ACTIVE] = -15;
    }
    cry->sprite[1] = 89;
    cry->duration = cry->active = 18 * 60;
    cry->temp = SK_WARCRY;
    cry->power = power / 2;

    target.add_spell(cry);

    chlog(c.nr(), "Cast Warcry on %s", target->name);

    fx_add_effect(FX_EVILMAGIC, 0, target->x, target->y, 0);

    return 1;
}

void WarcrySkill::use(Character c) const
{
    int power, xf, yf, xt, yt, x, y, hit = 0, miss = 0;

    if (c->a_end < 150 * 1000) {
        c.log(0, "You're too exhausted!\n");
        return;
    }

    c->a_end -= 150 * 1000;

    power = c->skill[SK_WARCRY][ST_TOTAL];

    xf = max(1, c->x - 10);
    yf = max(1, c->y - 10);
    xt = min(MAPX - 1, c->x + 10);
    yt = min(MAPY - 1, c->y + 10);

    for (x = xf; x < xt; x++) {
        for (y = yf; y < yt; y++) {
            if (Character co = Tile::at(x, y).character()) {
                if (frighten(c, co, power)) {
                    /* CS, 000209: Remember PvP attacks */
                    c.remember_pvp(co);
                    co.log(0, "You hear %s's warcry. You feel frightened and immobilized.\n", c->name);
                    hit++;
                } else {
                    co.log(0, "You hear %s's warcry.\n", c->name);
                    miss++;
                }
            }
        }
    }
    c.log(1, "You cry out loud and clear. You affected %d of %d creatures in range.\n", hit, hit + miss);
}

const char *at_name[5] = {"Braveness", "Willpower", "Intuition", "Agility", "Strength"};

void Character::item_info(Item in, int look) const
{
    Character cn = *this;
    int n;

    // if (!look) {
    cn.log(1, "%s:\n", in->name);
    // }
    cn.log(1, "Stat         Mod0 Mod1 Min\n");
    for (n = 0; n < MAXATTRIB; n++) {
        if (!in->attrib[n][IB_WORN] && !in->attrib[n][IB_ACTIVE] && !in->attrib[n][IB_REQUIRED]) {
            continue;
        }
        cn.log(1, "%-12.12s %+4d %+4d %3d\n", at_name[n], in->attrib[n][IB_WORN], in->attrib[n][IB_ACTIVE],
               in->attrib[n][IB_REQUIRED]);
    }

    if (in->hp[IB_WORN] || in->hp[IB_ACTIVE] || in->hp[IB_REQUIRED]) {
        cn.log(1, "%-12.12s %+4d %+4d %3d\n", "Hitpoints", in->hp[IB_WORN], in->hp[IB_ACTIVE], in->hp[IB_REQUIRED]);
    }

    if (in->end[IB_WORN] || in->end[IB_ACTIVE] || in->end[IB_REQUIRED]) {
        cn.log(1, "%-12.12s %+4d %+4d %3d\n", "Endurance", in->end[IB_WORN], in->end[IB_ACTIVE], in->end[IB_REQUIRED]);
    }

    if (in->mana[IB_WORN] || in->mana[IB_ACTIVE] || in->mana[IB_REQUIRED]) {
        cn.log(1, "%-12.12s %+4d %+4d %3d\n", "Mana", in->mana[IB_WORN], in->mana[IB_ACTIVE], in->mana[IB_REQUIRED]);
    }

    for (n = 0; n < MAXSKILL; n++) {
        if (!in->skill[n][IB_WORN] && !in->skill[n][IB_ACTIVE] && !in->skill[n][IB_REQUIRED]) {
            continue;
        }
        cn.log(1, "%-12.12s %+4d %+4d %3d\n", skilltab[n].name, in->skill[n][IB_WORN], in->skill[n][IB_ACTIVE],
               in->skill[n][IB_REQUIRED]);
    }

    if (in->weapon[0] || in->weapon[1]) {
        cn.log(1, "%-12.12s %+4d %+4d\n", "Weapon", in->weapon[0], in->weapon[1]);
    }
    if (in->armor[0] || in->armor[1]) {
        cn.log(1, "%-12.12s %+4d %+4d\n", "Armor", in->armor[0], in->armor[1]);
    }
    if (in->light[0] || in->light[1]) {
        cn.log(1, "%-12.12s %+4d %+4d\n", "Light", in->light[0], in->light[1]);
    }

    if (in->power) {
        cn.log(1, "%-12.12s %+4d", "Power", in->power);
    }

    if (in->min_rank) {
        cn.log(1, "%-12.12s %+4d", "Min. Rank", in->min_rank);
    }
}

void Character::char_info(Character co) const
{
    Character cn = *this;
    int n, flag = 0, n1 = -1, n2 = -1;

    cn.log(1, "%s:\n", co->name);
    cn.log(1, " \n");
    for (auto [slot, it] : co.spells()) {
        cn.log(1, "%s for %dm %ds power of %d\n", it->name, it->active / (18 * 60), (it->active / 18) % 60, it->power);
        flag = 1;
    }
    if (!flag) {
        cn.log(1, "No spells active.\n");
    }
    cn.log(1, " \n");

    for (n = 0; n < MAXSKILL; n++) {
        if (co->skill[n][ST_BARE] && n1 == -1) {
            n1 = n;
        } else if (co->skill[n][ST_BARE] && n2 == -1) {
            n2 = n;
        }

        if (n1 != -1 && n2 != -1) {
            cn.log(1, "%-12.12s %3d/%3d  !  %-12.12s %3d/%3d\n", skilltab[n1].name, co->skill[n1][ST_BARE],
                   co->skill[n1][ST_TOTAL], skilltab[n2].name, co->skill[n2][ST_BARE], co->skill[n2][ST_TOTAL]);
            n1 = -1;
            n2 = -1;
        }
    }

    if (n1 != -1) {
        cn.log(1, "%-12.12s %3d/%3d\n", skilltab[n1].name, co->skill[n1][ST_BARE], co->skill[n1][ST_TOTAL]);
    }

    cn.log(1, "%-12.12s %3d/%3d  !  %-12.12s %3d/%3d\n", at_name[0], co->attrib[0][ST_BARE], co->attrib[0][ST_TOTAL],
           at_name[1], co->attrib[1][ST_BARE], co->attrib[1][ST_TOTAL]);
    cn.log(1, "%-12.12s %3d/%3d  !  %-12.12s %3d/%3d\n", at_name[2], co->attrib[2][ST_BARE], co->attrib[2][ST_TOTAL],
           at_name[3], co->attrib[3][ST_BARE], co->attrib[3][ST_TOTAL]);
    cn.log(1, "%-12.12s %3d/%3d\n", at_name[4], co->attrib[4][ST_BARE], co->attrib[4][ST_TOTAL]);

    cn.log(1, " \n");
}

void IdentifySpell::use(Character c) const
{
    int power;

    if (is_exhausted(c)) {
        return;
    }

    if (spellcost(c, 25)) {
        return;
    }

    Item it((int)c->citem);
    Character target;
    if (it && it.sane()) {
        power = it->power;
    } else {
        if ((target = Character(c->skill_target1))) {
            power = target->skill[SK_RESIST][ST_TOTAL];
        } else {
            target = c;
            power = 10;
        }
        it = Item();
    }

    if (c.chance_base(c->skill[SK_IDENT][ST_TOTAL], 18, power)) {
        return;
    }

    c.play_sound(c->sound + 1, -150, 0);
    chlog(c.nr(), "Cast Identify");

    if (it) {
        c.item_info(it, 0);
        it->flags ^= IF_IDENTIFIED;
        if (!it.has(IF_IDENTIFIED)) {
            c.log(1, "Identify data removed from item.\n");
        }
    } else {
        c.char_info(target);
        fx_add_effect(FX_GOODMAGIC, 0, target->x, target->y, 0);
    }

    add_exhaust(c, TICKS * 2);
    fx_add_effect(FX_CASTERMAGIC, 0, c->x, c->y, 0);

    //      Character(cn)->errno=ERR_SUCCESS;
}

void BlastSpell::use(Character c) const
{
    int dam, power, cost;

    Character target(c->skill_target1);
    if (target) {
        ;
    } else if (c->attack_cn != 0) {
        target = Character(c->attack_cn);
    } else {
        target = c;
    }

    if (!c.sees(target)) {
        c.log(0, "You cannot see your target.\n");
        return;
    }

    if (c == target) {
        c.log(0, "You cannot blast yourself!\n");
        return;
    }

    if (target.has(CF_STONED)) {
        c.log(0, "Your target is lagging. Try again later.\n");
        return;
    }

    if (!c.may_attack(target, 1)) {
        chlog(c.nr(), "Prevented from attacking %s (%d)", target->name, target.nr());
        return;
    }

    /* CS, 000209: Remember PvP attacks */
    c.remember_pvp(target);
    if (is_exhausted(c)) {
        return;
    }

    power = c->skill[SK_BLAST][ST_TOTAL];

    power = spell_race_mod(spell_immunity(power, target->skill[SK_IMMUN][ST_TOTAL]), c->kindred);

    dam = power * 2;

    cost = dam / 8 + 5;
    if (c.is_player() && (c->kindred & (KIN_HARAKIM | KIN_ARCHHARAKIM))) {
        cost /= 3;
    }

    if (spellcost(c, cost)) {
        return;
    }

    if (chance(c, 18)) {
        if (c != target && target->skill[SK_SENSE][ST_TOTAL] > c->skill[SK_BLAST][ST_TOTAL] + 5) {
            target.log(0, "%s tried to cast blast on you but failed.\n", c->reference);
            if (!target.is_ignoring_spells()) {
                target.notify(NT_GOTMISS, c.nr(), 0, 0, 0);
            }
        }
        return;
    }

    /* the blast hitting co */
    auto blast = [&](Character co) {
        chlog(c.nr(), "Cast Blast on %s", co->name);

        int tmp = co.hurt(c, dam, 1);

        if (tmp < 1) {
            c.log(0, "You cannot penetrate %s's armor.\n", co->reference);
        } else {
            c.log(1, "You blast %s for %d HP.\n", co->reference, tmp);
        }

        fx_add_effect(FX_EVILMAGIC, 0, co->x, co->y, 0);
    };

    game().map.area_sound(target, Character(), target->x, target->y, c->sound + 6);
    target.play_sound(c->sound + 6, -150, 0);

    blast(target);

    dam = dam / 2 + dam / 4;

    /* and, weaker, those next to the caster who attack it */
    for (int off : {1, -1, MAPX, -MAPX}) {
        Character co = Tile(c.pos() + off).character();
        if (co && co->attack_cn == c.nr() && target != co) {
            blast(co);
        }
    }

    add_exhaust(c, TICKS * 6);

    fx_add_effect(FX_CASTERMAGIC, 0, c->x, c->y, 0);
}

void RepairSkill::use(Character c) const
{
    int chan, die;

    Item it((int)c->citem);
    if (!it || !it.sane()) { /* nothing, money (0x80000000 | amount) or a build marker */
        c.log(0, "Repair. Repair what?\n");
        return;
    }
    if (it->damage_state == 0) {
        c.log(0, "That isn't damaged.\n");
        return;
    }
    if (it->power > c->skill[SK_REPAIR][ST_TOTAL] || (it.has(IF_NOREPAIR))) {
        c.log(0, "That's too difficult for you.\n");
        return;
    }
    if ((unsigned int)c->a_end < it->power * 1000) {
        c.log(0, "You're too exhausted to repair that.\n");
        return;
    }
    c->a_end -= it->power * 1000;

    if (it->power) {
        chan = c->skill[SK_REPAIR][ST_TOTAL] * 15 / it->power;
    } else {
        chan = 18;
    }
    if (chan < 0) {
        chan = 0;
    }
    if (chan > 18) {
        chan = 18;
    }

    die = RANDOM(20);

    if (die <= chan) {
        Item fresh = Item::create(it->temp);
        if (!fresh) {
            c.log(0, "You failed.\n");
            return;
        }
        it->used = USE_EMPTY;
        c->citem = fresh.nr();
        fresh->carried = c.nr();
        c.log(1, "Success!\n");
    } else {
        c.log(0, "You failed.\n");
        c.damage_held(1000000); // make sure it reaches the next state
        if (die - chan > 3) {
            c.damage_held(1000000);
        }
        if (die - chan > 6) {
            c.damage_held(1000000);
        }
    }
    chlog(c.nr(), "Cast Repair");
}

void RecallSpell::use(Character c) const
{
    if (is_exhausted(c)) {
        return;
    }

    if (spellcost(c, 15)) {
        return;
    }
    if (chance(c, 18)) {
        return;
    }

    Item spell_item = Item::create(IT_BLANK);
    if (!spell_item) {
        xlog("god_create_item failed in skill_recall");
        return;
    }

    strcpy(spell_item->name, "Recall");
    spell_item->flags |= IF_SPELL;
    spell_item->sprite[1] = 90;
    spell_item->duration = spell_item->active = max(TICKS / 2, 60 - (c->skill[SK_RECALL][ST_TOTAL] / 4));
    spell_item->temp = SK_RECALL;
    spell_item->power = c->skill[SK_RECALL][ST_TOTAL];
    spell_item.set_data(IDD_RECALL_X, c->temple_x);
    spell_item.set_data(IDD_RECALL_Y, c->temple_y);

    if (!c.add_spell(spell_item)) {
        c.log(1, "Magical interference neutralised the %s's effect.\n", spell_item->name);
        return;
    }
    chlog(c.nr(), "Cast Recall");

    add_exhaust(c, TICKS);

    fx_add_effect(FX_CASTERMAGIC, 0, c->x, c->y, 0);

    //      Character(cn)->errno=ERR_SUCCESS;
}

int StunSpell::cast(Character c, Character target, int power) const
{
    if (target.has(CF_IMMORTAL)) {
        return 0;
    }

    Item spell_item = Item::create(IT_BLANK);
    if (!spell_item) {
        xlog("god_create_item failed in skill_stun");
        return 0;
    }

    power = spell_immunity(power, target->skill[SK_IMMUN][ST_TOTAL]);

    power = spell_race_mod(power, c->kindred);
    strcpy(spell_item->name, "Stun");
    spell_item->flags |= IF_SPELL;
    spell_item->sprite[1] = 91;
    spell_item->duration = spell_item->active = power + TICKS;
    spell_item->temp = SK_STUN;
    spell_item->power = power;

    if (target->skill[SK_SENSE][ST_TOTAL] + 10 > power) {
        target.log(1, "%s cast stun on you.\n", c->reference);
    } else {
        target.log(0, "You have been stunned.\n");
    }
    c.log(1, "%s was stunned.\n", target->reference);
    if (!Character(target.nr()).is_ignoring_spells()) {
        target.notify(NT_GOTHIT, c.nr(), 0, 0, 0);
    }
    c.notify(NT_DIDHIT, target.nr(), 0, 0, 0);
    target.play_sound(c->sound + 7, -150, 0);
    c.play_sound(c->sound + 1, -150, 0);
    chlog(c.nr(), "Cast Stun on %s", target->name);
    if (!target.add_spell(spell_item)) {
        c.log(1, "Magical interference neutralised the %s's effect.\n", spell_item->name);
        return 0;
    }

    fx_add_effect(FX_EVILMAGIC, 0, target->x, target->y, 0);

    return 1;
}

void StunSpell::use(Character c) const
{
    Character target(c->skill_target1);
    if (target) {
        ;
    } else if (c->attack_cn != 0) {
        target = Character(c->attack_cn);
    } else {
        target = c;
    }

    if (c == target) {
        c.log(0, "You cannot stun yourself!\n");
        return;
    }

    if (!c.sees(target)) {
        c.log(0, "You cannot see your target.\n");
        return;
    }

    /* CS, 000209: Remember PvP attacks */
    c.remember_pvp(target);
    if (is_exhausted(c)) {
        return;
    }

    if (!c.may_attack(target, 1)) {
        chlog(c.nr(), "Prevented from attacking %s (%d)", target->name, target.nr());
        return;
    }

    if (spellcost(c, 20)) {
        return;
    }

    if (c.chance_base(c->skill[SK_STUN][ST_TOTAL], 12, target->skill[SK_RESIST][ST_TOTAL])) {
        if (c != target && target->skill[SK_SENSE][ST_TOTAL] > c->skill[SK_STUN][ST_TOTAL] + 5) {
            target.log(0, "%s tried to cast stun on you but failed.\n", c->reference);
            if (!target.is_ignoring_spells()) {
                target.notify(NT_GOTMISS, c.nr(), 0, 0, 0);
            }
        }
        return;
    }

    if (target.has(CF_IMMORTAL)) {
        c.log(0, "You lost your focus.\n");
        return;
    }
    cast(c, target, c->skill[SK_STUN][ST_TOTAL]);

    /* and those next to the caster who attack it */
    for (int off : {1, -1, MAPX, -MAPX}) {
        Character co = Tile(c.pos() + off).character();
        if (co && co->attack_cn == c.nr() && target != co) {
            if (c->skill[SK_STUN][ST_TOTAL] + RANDOM(20) > co->skill[SK_RESIST][ST_TOTAL] + RANDOM(20)) {
                cast(c, co, c->skill[SK_STUN][ST_TOTAL]);
            }
        }
    }

    fx_add_effect(FX_CASTERMAGIC, 0, c->x, c->y, 0);

    add_exhaust(c, TICKS * 3);

    //      Character(cn)->errno=ERR_SUCCESS;
}

void Character::remove_spells() const
{
    Character cn = *this;

    for (auto [slot, it] : cn.spells()) {
        it->used = USE_EMPTY;
        cn->spell[slot] = 0;
    }
    cn.update();
}

void DispelSpell::use(Character c) const
{
    int in, n, pwr = 0, nr = -1;

    Character target(c->skill_target1);
    if (!target) {
        target = c;
    }

    if (!c.sees(target)) {
        c.log(0, "You cannot see your target.\n");
        return;
    }

    if (is_exhausted(c)) {
        return;
    }

    /* Try removing curse from target */
    for (n = 0; n < MAXSPELL; n++) {
        if ((in = target->spell[n]) == 0) {
            continue;
        }
        if (Item(in)->temp == SK_CURSE) {
            nr = n;
            break;
        }
    }

    /* Try dispelling self */
    if (nr == -1 && target == c) {
        for (n = 0; n < MAXSPELL; n++) {
            in = target->spell[n];
            if (in == 0) {
                continue;
            }
            if (Item(in)->temp == SK_WIMPY) {
                continue;
            }
            nr = n;
            break;
        }
        if (n == 20) {
            c.log(0, "But you aren't spelled!\n");
            return;
        }
    }

    /* Try dispelling someone else (but not curse) */
    if (nr == -1) {
        for (n = 0; n < MAXSPELL; n++) {
            in = target->spell[n];
            if (in == 0) {
                continue;
            }
            if (Item(in)->temp == SK_WIMPY) {
                continue;
            }
            nr = n;
            break;
        }
        if (n == 20) {
            c.log(0, "%s isn't spelled!\n", target->name);
            return;
        }
        if (!c.may_attack(target, 1)) {
            chlog(c.nr(), "Prevented from dispelling %s\n", target->name);
            return;
        }
    }

    pwr = Item(in)->power;

    if (spellcost(c, 25)) {
        return;
    }

    if (c.chance_base(spell_race_mod(c->skill[SK_DISPEL][ST_TOTAL], c->kindred), 12, pwr)) {
        if (c != target && target->skill[SK_SENSE][ST_TOTAL] > c->skill[SK_DISPEL][ST_TOTAL] + 5) {
            target.log(0, "%s tried to cast dispel magic on you but failed.\n", c->reference);
        }
        return;
    }

    if (Character other = Character(c->skill_target1)) {
        Item gone((int)other->spell[nr]);
        gone->used = USE_EMPTY;
        other->spell[nr] = 0;
        other.update();
        /* CS, 000209: Remember PvP attacks */
        if (gone->temp != SK_CURSE) {
            c.remember_pvp(other);
        }

        if (other->skill[SK_SENSE][ST_TOTAL] + 10 > c->skill[SK_DISPEL][ST_TOTAL]) {
            other.log(1, "%s cast dispel magic on you.\n", c->reference);
        } else {
            other.log(0, "%s has been removed.\n", gone->name);
        }
        c.log(1, "Removed %s from %s.\n", gone->name, other->name);
        if (gone->temp != SK_CURSE && !other.is_player()) {
            if (!other.is_ignoring_spells()) {
                other.notify(NT_GOTHIT, c.nr(), 0, 0, 0);
            }
            c.notify(NT_DIDHIT, other.nr(), 0, 0, 0);
        }
        other.play_sound(c->sound + 1, -150, 0);
        c.play_sound(c->sound + 1, -150, 0);
        chlog(c.nr(), "Cast Dispel on %s", other->name);
        fx_add_effect(FX_GOODMAGIC, 0, other->x, other->y, 0);
    } else {
        Item gone((int)c->spell[nr]);
        gone->used = USE_EMPTY;
        c->spell[nr] = 0;
        c.update();

        c.log(1, "%s has been removed.\n", gone->name);
        c.play_sound(c->sound + 1, -150, 0);
        chlog(c.nr(), "Cast Dispel");
        fx_add_effect(FX_GOODMAGIC, 0, c->x, c->y, 0);
    }

    add_exhaust(c, TICKS * 2);

    fx_add_effect(FX_CASTERMAGIC, 0, c->x, c->y, 0);

    //      Character(cn)->errno=ERR_SUCCESS;
}

void GhostSpell::use(Character c) const
{
    int n, base = 0, tmp, pts = 0, z, m, idx;

    if (Character(c.nr()).is_building()) {
        c.log(0, "Not in build mode.\n");
        return;
    }

    if (c.is_player() && c.data(CHD_COMPANION)) {
        Character old = c.companion();
        if (old.sane() && old.data(CHD_MASTER) == c.nr() && !old.is_body() && old->used != USE_EMPTY) {
            c.log(0, "You may not have more than one Ghost Companion (%d).\n", old.nr());
            return;
        }
    }

    Character target(c->skill_target1);
    if (c == target) {
        target = Character();
    }

    if (target && !c.sees(target)) {
        c.log(0, "You cannot see your target.\n");
        return;
    }

    if (is_exhausted(c)) {
        return;
    }

    if (target && !c.may_attack(target, 1)) {
        chlog(c.nr(), "Prevented from attacking %s (%d)", target->name, target.nr());
        return;
    }

    if (spellcost(c, 45)) {
        return;
    }

    /* CS, 000109: No GC in Gatekeeper's room */
    if (c->x >= 39 && c->x <= 47 && c->y >= 594 && c->y <= 601) {
        c.log(0, "You must fight this battle alone.\n");
        return;
    }

    if (chance(c, 15)) {
        if (target && c != target && target->skill[SK_SENSE][ST_TOTAL] > c->skill[SK_GHOST][ST_TOTAL] + 5) {
            target.log(0, "%s tried to cast ghost companion on you but failed.\n", c->reference);
            if (!target.is_ignoring_spells()) {
                target.notify(NT_GOTMISS, c.nr(), 0, 0, 0);
            }
        }
        return;
    }

    Character ghost = Character::create(CT_COMPANION, 1);
    if (!ghost.place_near(c->x, c->y)) {
        ghost->used = USE_EMPTY;
        c.log(0, "The ghost companion could not materialize.\n");
        return;
    }

    if (target) {
        if (!target.is_ignoring_spells()) {
            target.notify(NT_GOTHIT, c.nr(), 0, 0, 0);
        }
        c.notify(NT_DIDHIT, target.nr(), 0, 0, 0);
    }

    if (c.is_player()) {
        c.set_data(CHD_COMPANION, ghost.nr());
    }

    base = (c->skill[SK_GHOST][ST_TOTAL] * 4) / 11;

    base = spell_race_mod(base, c->kindred);

    ghost.set_data(NPD_RESTPOS, 0);            // "reset experience earned" (sic: that counter is NPD_EXP)
    ghost.set_data(CHD_GROUP, 65536 + c.nr()); // set group
    ghost->kindred &= ~(KIN_MONSTER);

    if (target) {
        ghost->attack_cn = target.nr();
        idx = target.nr() | (target.identity() << 16);
        ghost.set_data(CHD_ENEMY1ST, idx); // add enemy to kill list
    }
    ghost.set_data(CHD_MASTER, c.nr());
    ghost.set_data(NPD_FOLLOW, c.nr());
    if (c.is_player()) {
        ghost.set_data(CHD_COMPANION, 0); // player GCs stay forever
    } else {
        ghost.set_data(CHD_COMPANION, globals()->ticker + TICKS * 60 * 5); // NPC GCs stay only for 5 minutes
    }
    ghost.set_data(NPD_NOSEEMASTER, globals()->ticker + COMPANION_TIMEOUT);

    strcpy(ghost->text[0], "#14#Yes! %s buys the farm!");
    strcpy(ghost->text[1], "#13#Yahoo! An enemy! Prepare to die, %s!");
    strcpy(ghost->text[3], "My successor will avenge me, %s!");
    ghost.set_data(CHD_TALKATIVE, CharTemplate(CT_COMPANION)->data[CHD_TALKATIVE]);

    ghost.set_data(NPD_DEATHTALK, 33);

    for (n = 0; n < MAXATTRIB; n++) {
        tmp = base;
        tmp = tmp * 3 / max(1, ghost->attrib[n][ST_DIFFICULTY]);
        ghost->attrib[n][ST_BARE] = max(10, min(ghost->attrib[n][ST_MAX], tmp));
    }

    for (n = 0; n < MAXSKILL; n++) {
        tmp = base;
        tmp = tmp * 3 / max(1, ghost->skill[n][ST_DIFFICULTY]);
        if (ghost->skill[n][ST_MAX]) {
            ghost->skill[n][ST_BARE] = min(ghost->skill[n][ST_MAX], tmp);
        }
    }

    ghost->hp[ST_BARE] = max(50, min(ghost->hp[ST_MAX], base * 5));
    ghost->end[ST_BARE] = max(50, min(ghost->end[ST_MAX], base * 5));
    ghost->mana[ST_BARE] = 0;

    // calculate experience
    for (z = 0; z < MAXATTRIB; z++) {
        for (m = 10; m < ghost->attrib[z][ST_BARE]; m++) {
            pts += RaiseCost::attrib(m, 3);
        }
    }

    for (m = 50; m < ghost->hp[ST_BARE]; m++) {
        pts += RaiseCost::hp(m, 3);
    }

    for (m = 50; m < ghost->end[ST_BARE]; m++) {
        pts += RaiseCost::end(m, 2);
    }

    for (m = 50; m < ghost->mana[ST_BARE]; m++) {
        pts += RaiseCost::mana(m, 3);
    }

    for (z = 0; z < MAXSKILL; z++) {
        for (m = 1; m < ghost->skill[z][ST_BARE]; m++) {
            pts += RaiseCost::skill(m, 2);
        }
    }

    ghost->points_tot = pts;
    ghost->gold = 0;
    ghost->a_hp = 999999;
    ghost->a_end = 999999;
    ghost->a_mana = 999999;

    ghost->alignment = c->alignment / 2;

    if (ghost->attrib[AT_AGIL][ST_BARE] >= 90 && ghost->attrib[AT_STREN][ST_BARE] >= 90) // titanium
    {
        ghost->armor_bonus = 48 + 32;
        ghost->weapon_bonus = 40 + 32;
    } else if (ghost->attrib[AT_AGIL][ST_BARE] >= 72 && ghost->attrib[AT_STREN][ST_BARE] >= 72) //crystal
    {
        ghost->armor_bonus = 36 + 28;
        ghost->weapon_bonus = 32 + 28;
    } else if (ghost->attrib[AT_AGIL][ST_BARE] >= 40 && ghost->attrib[AT_STREN][ST_BARE] >= 40) //gold
    {
        ghost->armor_bonus = 30 + 24;
        ghost->weapon_bonus = 24 + 24;
    } else if (ghost->attrib[AT_AGIL][ST_BARE] >= 24 && ghost->attrib[AT_STREN][ST_BARE] >= 24) //steel
    {
        ghost->armor_bonus = 24 + 20;
        ghost->weapon_bonus = 16 + 20;
    } else if (ghost->attrib[AT_AGIL][ST_BARE] >= 16 && ghost->attrib[AT_STREN][ST_BARE] >= 16) //bronze
    {
        ghost->armor_bonus = 18 + 16;
        ghost->weapon_bonus = 8 + 16;
    } else if (ghost->attrib[AT_AGIL][ST_BARE] >= 12 && ghost->attrib[AT_STREN][ST_BARE] >= 12) //leather
    {
        ghost->armor_bonus = 12 + 12;
        ghost->weapon_bonus = 8 + 12;
    } else if (ghost->attrib[AT_AGIL][ST_BARE] >= 10 && ghost->attrib[AT_STREN][ST_BARE] >= 10) //cloth
    {
        ghost->armor_bonus = 6 + 8;
        ghost->weapon_bonus = 8 + 8;
    }

    xlog("Created %s (%d) with base %d as Ghost Companion for %s", ghost->name, ghost.nr(), base, c->reference);

    /* CS, 000109: Less chatty GC */
    if (target) {
        ghost.speak(ghost->text[1], target->name);
    } else if (ghost.rank() < 6) // GC not yet Master Sergeant
    {
        ghost.speak("I shall defend you and obey your commands, %s. "
                    "I will WAIT, FOLLOW , be QUIET or ATTACK for you and tell you WHAT TIME. "
                    "You may also command me to TRANSFER my experience to you, though I'd rather you didn't.",
                    c->name);
    } else {
        ghost.speak("Thank you for creating me, %s!", c->name);
    }

    ghost.update();

    add_exhaust(c, TICKS * 4);

    fx_add_effect(FX_GOODMAGIC, 0, ghost->x, ghost->y, 0);
    fx_add_effect(FX_CASTERMAGIC, 0, c->x, c->y, 0);

    return;
}

int Character::is_facing(Character co) const
{
    Character cn = *this;
    int ok = 0;

    switch (cn->dir) {
    case DX_RIGHT:
        if (cn->x + 1 == co->x && cn->y == co->y) {
            ok = 1;
        }
        break;
    case DX_LEFT:
        if (cn->x - 1 == co->x && cn->y == co->y) {
            ok = 1;
        }
        break;
    case DX_UP:
        if (cn->x == co->x && cn->y - 1 == co->y) {
            ok = 1;
        }
        break;
    case DX_DOWN:
        if (cn->x == co->x && cn->y + 1 == co->y) {
            ok = 1;
        }
        break;
    default:
        break;
    }

    return ok;
}

int Character::is_back(Character co) const
{
    Character cn = *this;
    int ok = 0;

    switch (cn->dir) {
    case DX_LEFT:
        if (cn->x + 1 == co->x && cn->y == co->y) {
            ok = 1;
        }
        break;
    case DX_RIGHT:
        if (cn->x - 1 == co->x && cn->y == co->y) {
            ok = 1;
        }
        break;
    case DX_DOWN:
        if (cn->x == co->x && cn->y - 1 == co->y) {
            ok = 1;
        }
        break;
    case DX_UP:
        if (cn->x == co->x && cn->y + 1 == co->y) {
            ok = 1;
        }
        break;
    default:
        break;
    }

    return ok;
}

static void nomagic(Character cn)
{
    cn.log(0, "Your magic fails. You seem to be unable to cast spells.\n");
}

/* Look up skills by name. Return the index of the skill in skilltab or -1 if not found.
   The matching algorithm tries to be very tolerant: It succeeds when either of the words
   ends or hits a blank with no discrepancy found so far.
   For compatibility reasons, it also decodes numeric skill values. */
int skill_lookup(char *name)
{
    int n, j;
    char *p, *q;

    if (*name == '\0') {
        return -1; // empty string does not match
    }
    if (name[0] == '0' && name[1] == '\0') {
        return 0; // special case: "0".
    }
    n = atoi(name); // try numeric
    if (!SANESKILL(n)) {
        return -1; // bad numeric
    }
    if (n > 0) {
        return n; // good numeric
    }
    // try alpha
    for (j = 0; j < MAXSKILL; j++) {
        for (p = name, q = skilltab[j].name; 1; p++, q++) {
            if (*p == '\0' || *q == '\0' || *q == ' ') {
                return j;
            }
            if (tolower(*p) != tolower(*q)) {
                break;
            }
        }
    }
    // fallen out of loop: not found
    return -1;
}

int Spell::cast(Character caster, Character target, int power) const
{
    return 0;
}

void PassiveSkill::use(Character c) const
{
    c.log(0, "%s", note_);
}

namespace {

const LightSpell light_spell{};
const ProtectSpell protect_spell{};
const EnhanceSpell enhance_spell{};
const BlessSpell bless_spell{};
const CurseSpell curse_spell{};
const IdentifySpell identify_spell{};
const BlastSpell blast_spell{};
const RepairSkill repair_skill{};
const RecallSpell recall_spell{};
const StunSpell stun_spell{};
const DispelSpell dispel_spell{};
const WimpySpell wimpy_spell{};
const HealSpell heal_spell{};
const GhostSpell ghost_spell{};
const MagicShieldSpell magic_shield_spell{};
const WarcrySkill warcry_skill{};

const PassiveSkill lock{
        "You cannot use this skill directly. Hold a lock-pick under your mouse cursor and click on the door.\n"};
const PassiveSkill immunity{"You use this skill automatically when someone casts evil spells on you.\n"};
const PassiveSkill when_still{"You use this skill automatically when you stand still.\n"};
const PassiveSkill when_fighting{"You use this skill automatically when you fight.\n"};
const PassiveSkill when_casting{"You use this skill automatically when you cast spells.\n"};

struct AbilityRow {
    int nr;
    const Ability *ability;
};

const AbilityRow ability_rows[] = {
        {SK_LIGHT, &light_spell},
        {SK_PROTECT, &protect_spell},
        {SK_ENHANCE, &enhance_spell},
        {SK_BLESS, &bless_spell},
        {SK_CURSE, &curse_spell},
        {SK_IDENT, &identify_spell},
        {SK_BLAST, &blast_spell},
        {SK_REPAIR, &repair_skill},
        {SK_LOCK, &lock},
        {SK_RECALL, &recall_spell},
        {SK_STUN, &stun_spell},
        {SK_DISPEL, &dispel_spell},
        {SK_WIMPY, &wimpy_spell},
        {SK_HEAL, &heal_spell},
        {SK_GHOST, &ghost_spell},
        {SK_MSHIELD, &magic_shield_spell},
        {SK_IMMUN, &immunity},
        {SK_REGEN, &when_still},
        {SK_REST, &when_still},
        {SK_MEDIT, &when_still},
        {SK_DAGGER, &when_fighting},
        {SK_SWORD, &when_fighting},
        {SK_AXE, &when_fighting},
        {SK_STAFF, &when_fighting},
        {SK_TWOHAND, &when_fighting},
        {SK_SURROUND, &when_fighting},
        {SK_CONCEN, &when_casting},
        {SK_WARCRY, &warcry_skill},
};

} // namespace

const Ability *ability(int nr)
{
    for (const AbilityRow &r : ability_rows) {
        if (r.nr == nr) {
            return r.ability;
        }
    }
    return nullptr;
}

const Spell *spell(int nr)
{
    return dynamic_cast<const Spell *>(ability(nr));
}

void Character::use_skill(int nr) const
{
    Character cn = *this;
    const Ability *a;

    //      cn->errno=ERR_FAILED;        // will be overriden later if another result is desired

    if (nr < 0 || nr >= MAXSKILL || !cn->skill[nr][ST_BARE]) { /* skill_target2 is stored state: check it here too */
        cn.log(0, "You cannot use this skill/spell.\n");
        return;
    }

    a = ability(nr);
    if (!a) {
        cn.log(0, "You cannot use this skill/spell.\n");
        return;
    }
    if (a->magic() && cn.has(CF_NOMAGIC)) {
        nomagic(cn);
        return;
    }
    a->use(cn);
}
