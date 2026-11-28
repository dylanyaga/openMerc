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

int friend_is_enemy(int cn, int cc)
{
    int co;

    if (!(co = world.chars[cn].attack_cn)) {
        return 0;
    }
    if (Character(cc).may_attack(Character(co), 0)) {
        return 0;
    }
    return 1;
}

int player_or_ghost(int cn, int co)
{
    if (!(world.chars[cn].flags & CF_PLAYER)) {
        return 1;
    }
    if (world.chars[co].flags & CF_PLAYER) {
        return 1;
    }
    if (world.chars[co].data[CHD_MASTER] == cn) {
        return 1;
    }

    return 0;
}

int spellcost(int cn, int cost)
{
    // concentrate:
    if (world.chars[cn].skill[SK_CONCEN][0]) {
        int t;

        t = cost * world.chars[cn].skill[SK_CONCEN][5] / 300;
        if (t > cost) {
            cost = 1;
        } else {
            cost -= t;
        }
    }
    if (cost * 1000 > world.chars[cn].a_mana) {
        Character(cn).log(0, "You don't have enough mana.\n");
        return -1;
    }
    world.chars[cn].a_mana -= cost * 1000;
    return 0;
}

int chance_base(int cn, int skill, int d20, int power)
{
    int chance;

    chance = d20 * skill / max(1, power);

    if (world.chars[cn].flags & (CF_PLAYER)) {
        if (world.chars[cn].luck < 0) {
            chance += world.chars[cn].luck / 500 - 1;
        }
    }

    if (chance < 0) {
        chance = 0;
    }
    if (chance > 18) {
        chance = 18;
    }

    if (RANDOM(20) > chance || power > skill + (skill / 2)) {
        Character(cn).log(0, "You lost your focus!\n");
        return -1;
    }
    return 0;
}

int chance(int cn, int d20)
{
    if (world.chars[cn].flags & (CF_PLAYER)) {
        if (world.chars[cn].luck < 0) {
            d20 += world.chars[cn].luck / 500 - 1;
        }
    }

    if (d20 < 0) {
        d20 = 0;
    }
    if (d20 > 18) {
        d20 = 18;
    }

    if (RANDOM(20) > d20) {
        Character(cn).log(0, "You lost your focus!\n");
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

    if (world.globals->newmoon) {
        mod -= 0.15;
    }
    if (world.globals->fullmoon) {
        mod += 0.15;
    }

    return (int)(power * mod);
}

int add_spell(int cn, int in)
{
    int n, in2, weak = 999, weakest = 99;
    int m;

    m = world.chars[cn].x + world.chars[cn].y * MAPX;
    if (world.map[m].flags & CF_NOMAGIC) {
        return 0;
    }

    // overwrite spells if same spell is cast twice and the new spell is more powerfull
    for (n = 0; n < 20; n++) {
        if ((in2 = world.chars[cn].spell[n]) != 0) {
            if (world.items[in2].temp == world.items[in].temp) {
                if (world.items[in].power < world.items[in2].power && world.items[in2].active > TICKS * 60) {
                    world.items[in].used = USE_EMPTY;
                    return 0;
                }
                world.items[in2].used = USE_EMPTY;
                break;
            }
        }
    }

    if (n == 20) {
        for (n = 0; n < 20; n++) {
            if (!(in2 = world.chars[cn].spell[n])) {
                break;
            }
            if (world.items[in2].power < (unsigned int)weak) {
                weak = world.items[in2].power;
                weakest = n;
            }
        }
        if (n == 20) // overwrite weakest spell if it is weaker than the new spell
        {
            if (weak < 999 && (unsigned int)weak < world.items[in].power) {
                n = weakest;
                if ((in2 = world.chars[cn].spell[n]) != 0) {
                    world.items[in2].used = USE_EMPTY;
                }
            } else {
                world.items[in].used = USE_EMPTY;
                return 0;
            }
        }
    }

    world.chars[cn].spell[n] = in;
    world.items[in].carried = cn;

    Character(cn).update();

    return 1;
}

int is_exhausted(int cn)
{
    int n, in;

    for (n = 0; n < 20; n++) {
        if ((in = world.chars[cn].spell[n]) != 0 && world.items[in].temp == SK_BLAST) {
            break;
        }
    }
    if (n < 20) {
        Character(cn).log(0, "You are still exhausted from your last spell!\n");
        return 1;
    }
    return 0;
}

void add_exhaust(int cn, int len)
{
    int in;

    in = Item::create(IT_BLANK).nr();
    if (!in) {
        xlog("god_create_item failed in add_exhaust");
        return;
    }

    strcpy(world.items[in].name, "Spell Exhaustion");
    world.items[in].flags |= IF_SPELL;
    world.items[in].sprite[1] = 97;
    world.items[in].duration = world.items[in].active = len;
    world.items[in].temp = SK_BLAST;
    world.items[in].power = 255;

    add_spell(cn, in);
}

void spell_from_item(int cn, int in2)
{
    int in, n;

    if (world.chars[cn].flags & CF_NOMAGIC) {
        Character(cn).log(0, "The magic didn't work! Must be external influences.\n");
        return;
    }

    in = Item::create(IT_BLANK).nr();
    if (!in) {
        xlog("god_create_item failed in skill_from_item");
        return;
    }

    strcpy(world.items[in].name, world.items[in2].name);
    world.items[in].flags |= IF_SPELL;

    world.items[in].armor[1] = world.items[in2].armor[1];
    world.items[in].weapon[1] = world.items[in2].weapon[1];

    world.items[in].hp[1] = world.items[in2].hp[1];
    world.items[in].end[1] = world.items[in2].end[1];
    world.items[in].mana[1] = world.items[in2].mana[1];
    world.items[in].sprite_override = world.items[in2].sprite_override;

    for (n = 0; n < 5; n++) {
        world.items[in].attrib[n][1] = world.items[in2].attrib[n][1];
    }
    for (n = 0; n < 50; n++) {
        world.items[in].skill[n][1] = world.items[in2].skill[n][1];
    }

    if (world.items[in2].data[IDD_WEAPON_SPELLSPRITE]) {
        world.items[in].sprite[1] = world.items[in2].data[IDD_WEAPON_SPELLSPRITE];
    } else {
        world.items[in].sprite[1] = 93;
    }
    world.items[in].duration = world.items[in].active = world.items[in2].duration;
    if (world.items[in2].data[IDD_WEAPON_SPELLTEMP]) {
        world.items[in].temp = world.items[in2].data[IDD_WEAPON_SPELLTEMP];
    } else {
        world.items[in].temp = 101;
    }
    world.items[in].power = world.items[in2].power;

    if (!add_spell(cn, in)) {
        Character(cn).log(1, "Magical interference neutralised the %s's effect.\n", world.items[in].name);
        return;
    }
    Character(cn).log(1, "You feel changed.\n");

    char_play_sound(cn, world.chars[cn].sound + 1, -150, 0);
}

int LightSpell::cast(Character c, Character target, int power) const
{
    int cn = c.nr();
    int co = target.nr();
    int in;

    in = Item::create(IT_BLANK).nr();
    if (!in) {
        xlog("god_create_item failed in skill_light");
        return 0;
    }

    power = spell_race_mod(power, world.chars[cn].kindred);
    strcpy(world.items[in].name, "Light");
    world.items[in].flags |= IF_SPELL;
    world.items[in].light[1] = min(250, power * 4);
    world.items[in].sprite[1] = 85;
    world.items[in].duration = world.items[in].active = 18 * 60 * 30;
    world.items[in].temp = SK_LIGHT;
    world.items[in].power = power;

    if (cn != co) {
        if (!add_spell(co, in)) {
            Character(cn).log(1, "Magical interference neutralised the %s's effect.\n", world.items[in].name);
            return 0;
        }
        if (world.chars[co].skill[SK_SENSE][5] + 10 > power) {
            Character(co).log(1, "%s cast light on you.\n", world.chars[cn].reference);
        } else {
            Character(co).log(1, "You start to emit light.\n");
        }
        game().map.area_log(Character(co), Character(), world.chars[co].x, world.chars[co].y, 2,
                            "%s starts to emit light.\n", world.chars[co].name);
        char_play_sound(co, world.chars[cn].sound + 1, -150, 0);
        char_play_sound(cn, world.chars[cn].sound + 1, -150, 0);
        chlog(cn, "Cast Light on %s", world.chars[co].name);
        fx_add_effect(FX_GOODMAGIC, 0, world.chars[co].x, world.chars[co].y, 0);
    } else {
        if (!add_spell(cn, in)) {
            Character(cn).log(1, "Magical interference neutralised the %s's effect.\n", world.items[in].name);
            return 0;
        }
        Character(cn).log(1, "You start to emit light.\n");
        char_play_sound(cn, world.chars[cn].sound + 1, -150, 0);
        if (world.chars[cn].flags & (CF_PLAYER)) {
            chlog(cn, "Cast Light");
        }
        fx_add_effect(FX_GOODMAGIC, 0, world.chars[cn].x, world.chars[cn].y, 0);
    }

    fx_add_effect(FX_CASTERMAGIC, 0, world.chars[cn].x, world.chars[cn].y, 0);

    return 1;
}

void LightSpell::use(Character c) const
{
    int cn = c.nr();
    int co;

    if (world.chars[cn].flags & CF_PLAYER) {
        world.chars[cn].data[CHD_SAYCOUNT] += CNTSAY;
        if (world.chars[cn].data[CHD_SAYCOUNT] > MAXSAY) {
            Character(cn).log(0, "Oops, you're a bit too fast for me!\n");
            return;
        }
    }

    if ((co = world.chars[cn].skill_target1)) {
        ;
    } else {
        co = cn;
    }

    if (!Character(cn).sees(Character(co))) {
        Character(cn).log(0, "You cannot see your target.\n");
        return;
    }

    if (is_exhausted(cn)) {
        return;
    }

    if (spellcost(cn, 5)) {
        return;
    }
    if (chance(cn, 18)) {
        if (cn != co && world.chars[co].skill[SK_SENSE][5] > world.chars[cn].skill[SK_LIGHT][5] + 5) {
            Character(co).log(1, "%s tried to cast light on you but failed.\n", world.chars[cn].reference);
        }
        return;
    }

    cast(Character(cn), Character(co), world.chars[cn].skill[SK_LIGHT][5]);

    add_exhaust(cn, TICKS / 4);
}

int spellpower(int cn)
{
    return world.chars[cn].attrib[AT_AGIL][0] + world.chars[cn].attrib[AT_STREN][0] +
           world.chars[cn].attrib[AT_INT][0] + world.chars[cn].attrib[AT_WILL][0] + world.chars[cn].attrib[AT_BRAVE][0];
}

int ProtectSpell::cast(Character c, Character target, int power) const
{
    int cn = c.nr();
    int co = target.nr();
    int in, tmp;

    in = Item::create(IT_BLANK).nr();
    if (!in) {
        xlog("god_create_item failed in skill_protect");
        return 0;
    }

    if (power > (tmp = spellpower(co))) {
        if (cn != co) {
            Character(cn).log(1, "Seeing that %s is not powerful enough for your spell, you reduced its strength.\n",
                              world.chars[co].reference);
        } else {
            Character(cn).log(1, "You are not powerful enough to use the full strength of this spell.\n");
        }
        power = tmp;
    }

    power = spell_race_mod(power, world.chars[cn].kindred);
    strcpy(world.items[in].name, "Protection");
    world.items[in].flags |= IF_SPELL;
    world.items[in].armor[1] = power / 4 + 4;
    world.items[in].sprite[1] = 86;
    world.items[in].duration = world.items[in].active = 18 * 60 * 10;
    world.items[in].temp = SK_PROTECT;
    world.items[in].power = power;

    if (cn != co) {
        if (!add_spell(co, in)) {
            Character(cn).log(1, "Magical interference neutralised the %s's effect.\n", world.items[in].name);
            return 0;
        }
        if (world.chars[co].skill[SK_SENSE][5] + 10 > power) {
            Character(co).log(1, "%s cast protect on you.\n", world.chars[cn].reference);
        } else {
            Character(co).log(0, "You feel protected.\n");
        }
        Character(cn).log(1, "%s is now protected.\n", world.chars[co].name);
        char_play_sound(co, world.chars[cn].sound + 1, -150, 0);
        char_play_sound(cn, world.chars[cn].sound + 1, -150, 0);
        chlog(cn, "Cast Protect on %s", world.chars[co].name);
        fx_add_effect(FX_GOODMAGIC, 0, world.chars[co].x, world.chars[co].y, 0);
    } else {
        if (!add_spell(cn, in)) {
            Character(cn).log(1, "Magical interference neutralised the %s's effect.\n", world.items[in].name);
            return 0;
        }
        Character(cn).log(1, "You feel protected.\n");
        char_play_sound(cn, world.chars[cn].sound + 1, -150, 0);
        if (world.chars[cn].flags & (CF_PLAYER)) {
            chlog(cn, "Cast Protect");
        }
        fx_add_effect(FX_GOODMAGIC, 0, world.chars[cn].x, world.chars[cn].y, 0);
    }

    fx_add_effect(FX_CASTERMAGIC, 0, world.chars[cn].x, world.chars[cn].y, 0);

    return 1;
}

void ProtectSpell::use(Character c) const
{
    int cn = c.nr();
    int co;

    if (!world.chars[cn].skill[SK_PROTECT][5]) {
        return;
    }

    if ((co = world.chars[cn].skill_target1)) {
        ;
    } else {
        co = cn;
    }

    if (!Character(cn).sees(Character(co))) {
        Character(cn).log(0, "You cannot see your target.\n");
        return;
    }

    if (is_exhausted(cn)) {
        return;
    }

    if (!player_or_ghost(cn, co)) {
        Character(cn).log(0, "Changed target of spell from %s to %s.\n", world.chars[co].name, world.chars[cn].name);
        co = cn;
    }

    if (spellcost(cn, 15)) {
        return;
    }
    if (chance(cn, 18)) {
        if (cn != co && world.chars[co].skill[SK_SENSE][5] > world.chars[cn].skill[SK_PROTECT][5] + 5) {
            Character(co).log(1, "%s tried to cast protect on you but failed.\n", world.chars[cn].reference);
        }
        return;
    }

    cast(Character(cn), Character(co), world.chars[cn].skill[SK_PROTECT][5]);

    add_exhaust(cn, TICKS / 2);
}

int EnhanceSpell::cast(Character c, Character target, int power) const
{
    int cn = c.nr();
    int co = target.nr();
    int in, tmp;

    in = Item::create(IT_BLANK).nr();
    if (!in) {
        xlog("god_create_item failed in skill_enhance");
        return 0;
    }

    if (power > (tmp = spellpower(co))) {
        if (cn != co) {
            Character(cn).log(1, "Seeing that %s is not powerful enough for your spell, you reduced its strength.\n",
                              world.chars[co].reference);
        } else {
            Character(cn).log(1, "You are not powerful enough to use the full strength of this spell.\n");
        }
        power = tmp;
    }

    power = spell_race_mod(power, world.chars[cn].kindred);
    strcpy(world.items[in].name, "Enhance Weapon");
    world.items[in].flags |= IF_SPELL;
    world.items[in].weapon[1] = power / 4 + 4;
    world.items[in].sprite[1] = 87;
    world.items[in].duration = world.items[in].active = 18 * 60 * 10;
    world.items[in].temp = SK_ENHANCE;
    world.items[in].power = power;

    if (cn != co) {
        if (!add_spell(co, in)) {
            Character(cn).log(1, "Magical interference neutralised the %s's effect.\n", world.items[in].name);
            return 0;
        }
        if (world.chars[co].skill[SK_SENSE][5] + 10 > power) {
            Character(co).log(1, "%s cast enhance weapon on you.\n", world.chars[cn].reference);
        } else {
            Character(co).log(0, "Your weapon feels stronger.\n");
        }
        Character(cn).log(1, "%s's weapon is now stronger.\n", world.chars[co].name);
        char_play_sound(co, world.chars[cn].sound + 1, -150, 0);
        char_play_sound(cn, world.chars[cn].sound + 1, -150, 0);
        chlog(cn, "Cast Enhance on %s", world.chars[co].name);
        fx_add_effect(FX_GOODMAGIC, 0, world.chars[co].x, world.chars[co].y, 0);
    } else {
        if (!add_spell(cn, in)) {
            Character(cn).log(1, "Magical interference neutralised the %s's effect.\n", world.items[in].name);
            return 0;
        }
        Character(cn).log(1, "Your weapon feels stronger.\n");
        char_play_sound(cn, world.chars[cn].sound + 1, -150, 0);
        if (world.chars[cn].flags & (CF_PLAYER)) {
            chlog(cn, "Cast Enhance");
        }
        fx_add_effect(FX_GOODMAGIC, 0, world.chars[cn].x, world.chars[cn].y, 0);
    }

    fx_add_effect(FX_CASTERMAGIC, 0, world.chars[cn].x, world.chars[cn].y, 0);

    return 1;
}

void EnhanceSpell::use(Character c) const
{
    int cn = c.nr();
    int co;

    if ((co = world.chars[cn].skill_target1)) {
        ;
    } else {
        co = cn;
    }

    if (!Character(cn).sees(Character(co))) {
        Character(cn).log(0, "You cannot see your target.\n");
        return;
    }

    if (is_exhausted(cn)) {
        return;
    }

    if (!player_or_ghost(cn, co)) {
        Character(cn).log(0, "Changed target of spell from %s to %s.\n", world.chars[co].name, world.chars[cn].name);
        co = cn;
    }

    if (spellcost(cn, 15)) {
        return;
    }
    if (chance(cn, 18)) {
        if (cn != co && world.chars[co].skill[SK_SENSE][5] > world.chars[cn].skill[SK_ENHANCE][5] + 5) {
            Character(co).log(1, "%s tried to cast enhance weapon on you but failed.\n", world.chars[cn].reference);
        }
        return;
    }

    cast(Character(cn), Character(co), world.chars[cn].skill[SK_ENHANCE][5]);

    add_exhaust(cn, TICKS / 2);
}

int BlessSpell::cast(Character c, Character target, int power) const
{
    int cn = c.nr();
    int co = target.nr();
    int in, n, tmp;

    in = Item::create(IT_BLANK).nr();
    if (!in) {
        xlog("god_create_item failed in skill_bless");
        return 0;
    }

    if (power > (tmp = spellpower(co))) {
        if (cn != co) {
            Character(cn).log(1, "Seeing that %s is not powerful enough for your spell, you reduced its strength.\n",
                              world.chars[co].reference);
        } else {
            Character(cn).log(1, "You are not powerful enough to use the full strength of this spell.\n");
        }
        power = tmp;
    }

    power = spell_race_mod(power, world.chars[cn].kindred);
    strcpy(world.items[in].name, "Bless");
    world.items[in].flags |= IF_SPELL;
    for (n = 0; n < 5; n++) {
        world.items[in].attrib[n][1] = power / 5 + 3;
    }
    world.items[in].sprite[1] = 88;
    world.items[in].duration = world.items[in].active = 18 * 60 * 10;
    world.items[in].temp = SK_BLESS;
    world.items[in].power = power;

    if (cn != co) {
        if (!add_spell(co, in)) {
            Character(cn).log(1, "Magical interference neutralised the %s's effect.\n", world.items[in].name);
            return 0;
        }
        if (world.chars[co].skill[SK_SENSE][5] + 10 > power) {
            Character(co).log(1, "%s cast bless on you.\n", world.chars[cn].reference);
        } else {
            Character(co).log(0, "You have been blessed.\n");
        }
        Character(cn).log(1, "%s was blessed.\n", world.chars[co].name);
        char_play_sound(co, world.chars[cn].sound + 1, -150, 0);
        char_play_sound(cn, world.chars[cn].sound + 1, -150, 0);
        chlog(cn, "Cast Bless on %s", world.chars[co].name);
        fx_add_effect(FX_GOODMAGIC, 0, world.chars[co].x, world.chars[co].y, 0);
    } else {
        if (!add_spell(cn, in)) {
            Character(cn).log(1, "Magical interference neutralised the %s's effect.\n", world.items[in].name);
            return 0;
        }
        Character(cn).log(1, "You have been blessed.\n");
        char_play_sound(cn, world.chars[cn].sound + 1, -150, 0);
        if (world.chars[cn].flags & (CF_PLAYER)) {
            chlog(cn, "Cast Bless");
        }
        fx_add_effect(FX_GOODMAGIC, 0, world.chars[cn].x, world.chars[cn].y, 0);
    }

    fx_add_effect(FX_CASTERMAGIC, 0, world.chars[cn].x, world.chars[cn].y, 0);

    return 1;
}

void BlessSpell::use(Character c) const
{
    int cn = c.nr();
    int co;

    if ((co = world.chars[cn].skill_target1)) {
        ;
    } else {
        co = cn;
    }

    if (!Character(cn).sees(Character(co))) {
        Character(cn).log(0, "You cannot see your target.\n");
        return;
    }

    if (is_exhausted(cn)) {
        return;
    }

    if (!player_or_ghost(cn, co)) {
        Character(cn).log(0, "Changed target of spell from %s to %s.\n", world.chars[co].name, world.chars[cn].name);
        co = cn;
    }

    if (spellcost(cn, 35)) {
        return;
    }
    if (chance(cn, 18)) {
        if (cn != co && world.chars[co].skill[SK_SENSE][5] > world.chars[cn].skill[SK_BLESS][5] + 5) {
            Character(co).log(1, "%s tried to cast bless on you but failed.\n", world.chars[cn].reference);
        }
        return;
    }

    cast(Character(cn), Character(co), world.chars[cn].skill[SK_BLESS][5]);

    add_exhaust(cn, TICKS);
}

void WimpySpell::use(Character c) const
{
    int cn = c.nr();
    int in, n;

    for (n = 0; n < 20; n++) {
        if ((in = world.chars[cn].spell[n]) != 0) {
            if (world.items[in].temp == SK_WIMPY) {
                Character(cn).log(1, "Guardian Angel no longer active.\n");
                world.items[in].used = USE_EMPTY;
                world.chars[cn].spell[n] = 0;
                Character(cn).update();
                chlog(cn, "Removed Wimp");

                return;
            }
        }
    }

    if (world.chars[cn].a_end < 20000) {
        Character(cn).log(0, "You're too exhausted to call on your Guardian Angel.\n");
        return;
    }

    world.chars[cn].a_end -= 20000;

    in = Item::create(IT_BLANK).nr();
    if (!in) {
        xlog("god_create_item failed in skill_wimp");
        return;
    }

    strcpy(world.items[in].name, "Guardian Angel");
    world.items[in].flags |= IF_SPELL | IF_PERMSPELL;
    world.items[in].hp[0] = -1;
    world.items[in].end[0] = -1;
    world.items[in].mana[0] = -1;
    world.items[in].sprite[1] = 94;
    world.items[in].duration = world.items[in].active = 18 * 60 * 60 * 2;
    world.items[in].temp = SK_WIMPY;
    world.items[in].power = world.chars[cn].skill[SK_WIMPY][5];

    if (!add_spell(cn, in)) {
        Character(cn).log(1, "Magical interference neutralised the %s's effect.\n", world.items[in].name);
        return;
    }
    Character(cn).log(1, "Guardian Angel active!\n");
    char_play_sound(cn, world.chars[cn].sound + 1, -150, 0);
    chlog(cn, "Cast Wimp");

    fx_add_effect(FX_CASTERMAGIC, 0, world.chars[cn].x, world.chars[cn].y, 0);
    fx_add_effect(FX_GOODMAGIC, 0, world.chars[cn].x, world.chars[cn].y, 0);

    //      world.chars[cn].errno=ERR_SUCCESS;
}

int MagicShieldSpell::cast(Character c, Character target, int power) const
{
    int cn = c.nr();
    int co = target.nr();
    int in;

    in = Item::create(IT_BLANK).nr();
    if (!in) {
        xlog("god_create_item failed in skill_mshield");
        return 0;
    }

    strcpy(world.items[in].name, "Magic Shield");
    world.items[in].flags |= IF_SPELL;
    world.items[in].sprite[1] = 95;
    //world.items[in].duration=world.items[in].active=spell_race_mod(world.chars[cn].skill[SK_MSHIELD][5]*256,world.chars[cn].kindred);
    world.items[in].duration = world.items[in].active = spell_race_mod(power * 256, world.chars[cn].kindred);
    world.items[in].armor[1] = world.items[in].active / 1024 + 1;
    world.items[in].temp = SK_MSHIELD;
    world.items[in].power = world.items[in].active / 256;

    if (cn != co) {
        if (!add_spell(co, in)) {
            Character(cn).log(1, "Magical interference neutralised the %s's effect.\n", world.items[in].name);
            return 0;
        }
        if (world.chars[co].skill[SK_SENSE][5] + 10 > power) {
            Character(co).log(1, "%s cast magic shield on you.\n", world.chars[cn].reference);
        } else {
            Character(co).log(0, "Magic Shield active!\n");
        }
        Character(cn).log(1, "%s's Magic Shield activated.\n", world.chars[co].name);
        char_play_sound(co, world.chars[cn].sound + 1, -150, 0);
        char_play_sound(cn, world.chars[cn].sound + 1, -150, 0);
        chlog(cn, "Cast Magic Shield on %s", world.chars[co].name);
        fx_add_effect(FX_GOODMAGIC, 0, world.chars[co].x, world.chars[co].y, 0);
    } else {
        if (!add_spell(cn, in)) {
            Character(cn).log(1, "Magical interference neutralised the %s's effect.\n", world.items[in].name);
            return 0;
        }
        Character(cn).log(1, "Magic Shield active!\n");
        char_play_sound(cn, world.chars[cn].sound + 1, -150, 0);
        if (world.chars[cn].flags & (CF_PLAYER)) {
            chlog(cn, "Cast Magic Shield");
        }
        fx_add_effect(FX_GOODMAGIC, 0, world.chars[cn].x, world.chars[cn].y, 0);
    }

    fx_add_effect(FX_CASTERMAGIC, 0, world.chars[cn].x, world.chars[cn].y, 0);

    return 1;
}

void MagicShieldSpell::use(Character c) const
{
    int cn = c.nr();
    if (is_exhausted(cn)) {
        return;
    }

    if (spellcost(cn, 25)) {
        return;
    }
    if (chance(cn, 18)) {
        return;
    }

    cast(Character(cn), Character(cn), world.chars[cn].skill[SK_MSHIELD][5]);

    add_exhaust(cn, TICKS * 3);
}

int HealSpell::cast(Character c, Character target, int power) const
{
    int cn = c.nr();
    int co = target.nr();
    if (cn != co) {
        world.chars[co].a_hp += spell_race_mod(power * 2500, world.chars[cn].kindred);
        if (world.chars[co].a_hp > world.chars[co].hp[5] * 1000) {
            world.chars[co].a_hp = world.chars[co].hp[5] * 1000;
        }
        if (world.chars[co].skill[SK_SENSE][5] + 10 > power) {
            Character(co).log(1, "%s cast heal on you.\n", world.chars[cn].reference);
        } else {
            Character(co).log(0, "You have been healed.\n");
        }
        Character(cn).log(1, "%s was healed.\n", world.chars[co].name);
        char_play_sound(co, world.chars[cn].sound + 1, -150, 0);
        char_play_sound(cn, world.chars[cn].sound + 1, -150, 0);
        chlog(cn, "Cast Heal on %s", world.chars[co].name);
        fx_add_effect(FX_GOODMAGIC, 0, world.chars[co].x, world.chars[co].y, 0);
    } else {
        world.chars[cn].a_hp += power * 2500;
        if (world.chars[co].a_hp > world.chars[co].hp[5] * 1000) {
            world.chars[co].a_hp = world.chars[co].hp[5] * 1000;
        }
        Character(cn).log(1, "You have been healed.\n");
        char_play_sound(cn, world.chars[cn].sound + 1, -150, 0);
        if (world.chars[cn].flags & (CF_PLAYER)) {
            chlog(cn, "Cast Heal");
        }
        fx_add_effect(FX_GOODMAGIC, 0, world.chars[cn].x, world.chars[cn].y, 0);
    }

    fx_add_effect(FX_CASTERMAGIC, 0, world.chars[cn].x, world.chars[cn].y, 0);

    return 1;
}

void HealSpell::use(Character c) const
{
    int cn = c.nr();
    int co;

    if ((co = world.chars[cn].skill_target1)) {
        ;
    } else {
        co = cn;
    }

    if (!Character(cn).sees(Character(co))) {
        Character(cn).log(0, "You cannot see your target.\n");
        return;
    }

    if (is_exhausted(cn)) {
        return;
    }

    if (!player_or_ghost(cn, co)) {
        Character(cn).log(0, "Changed target of spell from %s to %s.\n", world.chars[co].name, world.chars[cn].name);
        co = cn;
    }

    if (spellcost(cn, 25)) {
        return;
    }
    if (chance(cn, 18)) {
        if (cn != co && world.chars[co].skill[SK_SENSE][5] > world.chars[cn].skill[SK_HEAL][5] + 5) {
            Character(co).log(1, "%s tried to cast heal on you but failed.\n", world.chars[cn].reference);
        }
        return;
    }

    cast(Character(cn), Character(co), world.chars[cn].skill[SK_HEAL][5]);

    add_exhaust(cn, TICKS * 2);
}

int CurseSpell::cast(Character c, Character target, int power) const
{
    int cn = c.nr();
    int co = target.nr();
    int in, n;

    if (world.chars[co].flags & CF_IMMORTAL) {
        return 0;
    }

    in = Item::create(IT_BLANK).nr();
    if (!in) {
        xlog("god_create_item failed in spell_curse");
        return 0;
    }

    power = spell_immunity(power, world.chars[co].skill[SK_IMMUN][5]);

    power = spell_race_mod(power, world.chars[cn].kindred);
    strcpy(world.items[in].name, "Curse");
    world.items[in].flags |= IF_SPELL;
    for (n = 0; n < 5; n++) {
        world.items[in].attrib[n][1] = -(power / 3); //(power/3+10);
    }
    world.items[in].sprite[1] = 89;
    world.items[in].duration = world.items[in].active = 18 * 60 * 2;
    world.items[in].temp = SK_CURSE;
    world.items[in].power = power;

    if (!add_spell(co, in)) {
        Character(cn).log(1, "Magical interference neutralised the %s's effect.\n", world.items[in].name);
        return 0;
    }
    if (world.chars[co].skill[SK_SENSE][5] + 10 > power) {
        Character(co).log(1, "%s cast curse on you.\n", world.chars[cn].reference);
    } else {
        Character(co).log(0, "You have been cursed.\n");
    }
    Character(cn).log(1, "%s was cursed.\n", world.chars[co].name);
    if (!IS_IGNORING_SPELLS(co)) {
        Character(co).notify(NT_GOTHIT, cn, 0, 0, 0);
    }
    Character(cn).notify(NT_DIDHIT, co, 0, 0, 0);
    char_play_sound(co, world.chars[cn].sound + 7, -150, 0);
    char_play_sound(cn, world.chars[cn].sound + 1, -150, 0);
    chlog(cn, "Cast Curse on %s", world.chars[co].name);
    fx_add_effect(FX_EVILMAGIC, 0, world.chars[co].x, world.chars[co].y, 0);

    return 1;
}

void CurseSpell::use(Character c) const
{
    int cn = c.nr();
    int co, co_orig, m;

    if ((co = world.chars[cn].skill_target1)) {
        ;
    } else if (world.chars[cn].attack_cn != 0) {
        co = world.chars[cn].attack_cn;
    } else {
        co = cn;
    }

    if (cn == co) {
        Character(cn).log(0, "You cannot curse yourself!\n");
        return;
    }

    if (!Character(cn).sees(Character(co))) {
        Character(cn).log(0, "You cannot see your target.\n");
        return;
    }

    /* CS, 000209: Remember PvP attacks */
    Character(cn).remember_pvp(Character(co));
    if (is_exhausted(cn)) {
        return;
    }

    if (spellcost(cn, 35)) {
        return;
    }

    if (!Character(cn).may_attack(Character(co), 1)) {
        chlog(cn, "Prevented from attacking %s (%d)", world.chars[co].name, co);
        return;
    }

    if (chance_base(cn, world.chars[cn].skill[SK_CURSE][5], 10, world.chars[co].skill[SK_RESIST][5])) {
        if (cn != co && world.chars[co].skill[SK_SENSE][5] > world.chars[cn].skill[SK_CURSE][5] + 5) {
            Character(co).log(0, "%s tried to cast curse on you but failed.\n", world.chars[cn].reference);
            if (!IS_IGNORING_SPELLS(co)) {
                Character(co).notify(NT_GOTMISS, cn, 0, 0, 0);
            }
        }
        return;
    }

    if (world.chars[co].flags & CF_IMMORTAL) {
        Character(cn).log(0, "You lost your focus.\n");
        return;
    }

    cast(Character(cn), Character(co), world.chars[cn].skill[SK_CURSE][5]);

    co_orig = co;

    m = world.chars[cn].x + world.chars[cn].y * MAPX;
    if ((co = world.map[m + 1].ch) != 0 && world.chars[co].attack_cn == cn && co_orig != co) {
        if (world.chars[cn].skill[SK_CURSE][5] + RANDOM(20) > world.chars[co].skill[SK_RESIST][5] + RANDOM(20)) {
            cast(Character(cn), Character(co), world.chars[cn].skill[SK_CURSE][5]);
        }
    }
    if ((co = world.map[m - 1].ch) != 0 && world.chars[co].attack_cn == cn && co_orig != co) {
        if (world.chars[cn].skill[SK_CURSE][5] + RANDOM(20) > world.chars[co].skill[SK_RESIST][5] + RANDOM(20)) {
            cast(Character(cn), Character(co), world.chars[cn].skill[SK_CURSE][5]);
        }
    }
    if ((co = world.map[m + MAPX].ch) != 0 && world.chars[co].attack_cn == cn && co_orig != co) {
        if (world.chars[cn].skill[SK_CURSE][5] + RANDOM(20) > world.chars[co].skill[SK_RESIST][5] + RANDOM(20)) {
            cast(Character(cn), Character(co), world.chars[cn].skill[SK_CURSE][5]);
        }
    }
    if ((co = world.map[m - MAPX].ch) != 0 && world.chars[co].attack_cn == cn && co_orig != co) {
        if (world.chars[cn].skill[SK_CURSE][5] + RANDOM(20) > world.chars[co].skill[SK_RESIST][5] + RANDOM(20)) {
            cast(Character(cn), Character(co), world.chars[cn].skill[SK_CURSE][5]);
        }
    }

    fx_add_effect(FX_CASTERMAGIC, 0, world.chars[cn].x, world.chars[cn].y, 0);

    add_exhaust(cn, TICKS * 4);

    //      world.chars[cn].errno=ERR_SUCCESS;
}

int WarcrySkill::frighten(Character c, Character target, int power) const
{
    int cn = c.nr();
    int co = target.nr();
    int n, in;

    // dont affect good NPCs unless they're a direct target
    if (world.chars[cn].attack_cn != co && world.chars[co].alignment == 10000) {
        return 0;
    }

    // dont attack those we may not attack anyway
    if (!Character(cn).may_attack(Character(co), 0)) {
        return 0;
    }

    // ignore those whose resistance is greater than our skill
    if (power < world.chars[co].skill[SK_RESIST][5]) {
        return 0;
    }

    // ignore those we grouped with
    for (n = 1; n < 10; n++) {
        if (world.chars[cn].data[n] == co) {
            return 0;
        }
    }

    // ignore the immortals
    if (world.chars[co].flags & CF_IMMORTAL) {
        return 0;
    }

    if (!IS_IGNORING_SPELLS(co)) {
        Character(co).notify(NT_GOTHIT, cn, 0, 0, 0);
    }

    in = Item::create(IT_BLANK).nr();
    if (!in) {
        xlog("god_create_item failed in skill_warcry");
        return 0;
    }

    strcpy(world.items[in].name, "War-Stun");
    world.items[in].flags |= IF_SPELL;
    world.items[in].sprite[1] = 91;
    world.items[in].duration = world.items[in].active = TICKS * 3;
    world.items[in].temp = SK_WARCRY2;
    world.items[in].power = power;

    add_spell(co, in);

    in = Item::create(IT_BLANK).nr();
    if (!in) {
        xlog("god_create_item failed in skill_warcry");
        return 0;
    }

    strcpy(world.items[in].name, "Warcry");
    world.items[in].flags |= IF_SPELL;
    for (n = 0; n < 5; n++) {
        world.items[in].attrib[n][1] = -15;
    }
    world.items[in].sprite[1] = 89;
    world.items[in].duration = world.items[in].active = 18 * 60;
    world.items[in].temp = SK_WARCRY;
    world.items[in].power = power / 2;

    add_spell(co, in);

    chlog(cn, "Cast Warcry on %s", world.chars[co].name);

    fx_add_effect(FX_EVILMAGIC, 0, world.chars[co].x, world.chars[co].y, 0);

    return 1;
}

void WarcrySkill::use(Character c) const
{
    int cn = c.nr();
    int power, xf, yf, xt, yt, x, y, co, hit = 0, miss = 0;

    if (world.chars[cn].a_end < 150 * 1000) {
        Character(cn).log(0, "You're too exhausted!\n");
        return;
    }

    world.chars[cn].a_end -= 150 * 1000;

    power = world.chars[cn].skill[SK_WARCRY][5];

    xf = max(1, world.chars[cn].x - 10);
    yf = max(1, world.chars[cn].y - 10);
    xt = min(MAPX - 1, world.chars[cn].x + 10);
    yt = min(MAPY - 1, world.chars[cn].y + 10);

    for (x = xf; x < xt; x++) {
        for (y = yf; y < yt; y++) {
            if ((co = world.map[x + y * MAPX].ch)) {
                if (frighten(Character(cn), Character(co), power)) {
                    /* CS, 000209: Remember PvP attacks */
                    Character(cn).remember_pvp(Character(co));
                    Character(co).log(0, "You hear %s's warcry. You feel frightened and immobilized.\n",
                                      world.chars[cn].name);
                    hit++;
                } else {
                    Character(co).log(0, "You hear %s's warcry.\n", world.chars[cn].name);
                    miss++;
                }
            }
        }
    }
    Character(cn).log(1, "You cry out loud and clear. You affected %d of %d creatures in range.\n", hit, hit + miss);
}

const char *at_name[5] = {"Braveness", "Willpower", "Intuition", "Agility", "Strength"};

void item_info(int cn, int in, int look)
{
    int n;

    // if (!look) {
    Character(cn).log(1, "%s:\n", world.items[in].name);
    // }
    Character(cn).log(1, "Stat         Mod0 Mod1 Min\n");
    for (n = 0; n < 5; n++) {
        if (!world.items[in].attrib[n][0] && !world.items[in].attrib[n][1] && !world.items[in].attrib[n][2]) {
            continue;
        }
        Character(cn).log(1, "%-12.12s %+4d %+4d %3d\n", at_name[n], world.items[in].attrib[n][0],
                          world.items[in].attrib[n][1], world.items[in].attrib[n][2]);
    }

    if (world.items[in].hp[0] || world.items[in].hp[1] || world.items[in].hp[2]) {
        Character(cn).log(1, "%-12.12s %+4d %+4d %3d\n", "Hitpoints", world.items[in].hp[0], world.items[in].hp[1],
                          world.items[in].hp[2]);
    }

    if (world.items[in].end[0] || world.items[in].end[1] || world.items[in].end[2]) {
        Character(cn).log(1, "%-12.12s %+4d %+4d %3d\n", "Endurance", world.items[in].end[0], world.items[in].end[1],
                          world.items[in].end[2]);
    }

    if (world.items[in].mana[0] || world.items[in].mana[1] || world.items[in].mana[2]) {
        Character(cn).log(1, "%-12.12s %+4d %+4d %3d\n", "Mana", world.items[in].mana[0], world.items[in].mana[1],
                          world.items[in].mana[2]);
    }

    for (n = 0; n < 50; n++) {
        if (!world.items[in].skill[n][0] && !world.items[in].skill[n][1] && !world.items[in].skill[n][2]) {
            continue;
        }
        Character(cn).log(1, "%-12.12s %+4d %+4d %3d\n", skilltab[n].name, world.items[in].skill[n][0],
                          world.items[in].skill[n][1], world.items[in].skill[n][2]);
    }

    if (world.items[in].weapon[0] || world.items[in].weapon[1]) {
        Character(cn).log(1, "%-12.12s %+4d %+4d\n", "Weapon", world.items[in].weapon[0], world.items[in].weapon[1]);
    }
    if (world.items[in].armor[0] || world.items[in].armor[1]) {
        Character(cn).log(1, "%-12.12s %+4d %+4d\n", "Armor", world.items[in].armor[0], world.items[in].armor[1]);
    }
    if (world.items[in].light[0] || world.items[in].light[1]) {
        Character(cn).log(1, "%-12.12s %+4d %+4d\n", "Light", world.items[in].light[0], world.items[in].light[1]);
    }

    if (world.items[in].power) {
        Character(cn).log(1, "%-12.12s %+4d", "Power", world.items[in].power);
    }

    if (world.items[in].min_rank) {
        Character(cn).log(1, "%-12.12s %+4d", "Min. Rank", world.items[in].min_rank);
    }
}

void char_info(int cn, int co)
{
    int n, in, flag = 0, n1 = -1, n2 = -1;

    Character(cn).log(1, "%s:\n", world.chars[co].name);
    Character(cn).log(1, " \n");
    for (n = 0; n < 20; n++) {
        if ((in = world.chars[co].spell[n]) != 0) {
            Character(cn).log(1, "%s for %dm %ds power of %d\n", world.items[in].name,
                              world.items[in].active / (18 * 60), (world.items[in].active / 18) % 60,
                              world.items[in].power);
            flag = 1;
        }
    }
    if (!flag) {
        Character(cn).log(1, "No spells active.\n");
    }
    Character(cn).log(1, " \n");

    for (n = 0; n < 50; n++) {
        if (world.chars[co].skill[n][0] && n1 == -1) {
            n1 = n;
        } else if (world.chars[co].skill[n][0] && n2 == -1) {
            n2 = n;
        }

        if (n1 != -1 && n2 != -1) {
            Character(cn).log(1, "%-12.12s %3d/%3d  !  %-12.12s %3d/%3d\n", skilltab[n1].name,
                              world.chars[co].skill[n1][0], world.chars[co].skill[n1][5], skilltab[n2].name,
                              world.chars[co].skill[n2][0], world.chars[co].skill[n2][5]);
            n1 = -1;
            n2 = -1;
        }
    }

    if (n1 != -1) {
        Character(cn).log(1, "%-12.12s %3d/%3d\n", skilltab[n1].name, world.chars[co].skill[n1][0],
                          world.chars[co].skill[n1][5]);
    }

    Character(cn).log(1, "%-12.12s %3d/%3d  !  %-12.12s %3d/%3d\n", at_name[0], world.chars[co].attrib[0][0],
                      world.chars[co].attrib[0][5], at_name[1], world.chars[co].attrib[1][0],
                      world.chars[co].attrib[1][5]);
    Character(cn).log(1, "%-12.12s %3d/%3d  !  %-12.12s %3d/%3d\n", at_name[2], world.chars[co].attrib[2][0],
                      world.chars[co].attrib[2][5], at_name[3], world.chars[co].attrib[3][0],
                      world.chars[co].attrib[3][5]);
    Character(cn).log(1, "%-12.12s %3d/%3d\n", at_name[4], world.chars[co].attrib[4][0], world.chars[co].attrib[4][5]);

    Character(cn).log(1, " \n");
}

void IdentifySpell::use(Character c) const
{
    int cn = c.nr();
    int co = 0, in = 0, power;

    if (is_exhausted(cn)) {
        return;
    }

    if (spellcost(cn, 25)) {
        return;
    }

    if ((in = world.chars[cn].citem) != 0 && IS_SANEITEM(in)) {
        power = world.items[in].power;
    } else {
        if ((co = world.chars[cn].skill_target1) != 0) {
            power = world.chars[co].skill[SK_RESIST][5];
        } else {
            co = cn;
            power = 10;
        }
        in = 0;
    }

    if (chance_base(cn, world.chars[cn].skill[SK_IDENT][5], 18, power)) {
        return;
    }

    char_play_sound(cn, world.chars[cn].sound + 1, -150, 0);
    chlog(cn, "Cast Identify");

    if (in) {
        item_info(cn, in, 0);
        world.items[in].flags ^= IF_IDENTIFIED;
        if (!(world.items[in].flags & IF_IDENTIFIED)) {
            Character(cn).log(1, "Identify data removed from item.\n");
        }
    } else {
        char_info(cn, co);
        fx_add_effect(FX_GOODMAGIC, 0, world.chars[co].x, world.chars[co].y, 0);
    }

    add_exhaust(cn, TICKS * 2);
    fx_add_effect(FX_CASTERMAGIC, 0, world.chars[cn].x, world.chars[cn].y, 0);

    //      world.chars[cn].errno=ERR_SUCCESS;
}

void BlastSpell::use(Character c) const
{
    int cn = c.nr();
    int co, dam, m, co_orig, tmp, power, cost;

    if ((co = world.chars[cn].skill_target1)) {
        ;
    } else if (world.chars[cn].attack_cn != 0) {
        co = world.chars[cn].attack_cn;
    } else {
        co = cn;
    }

    if (!Character(cn).sees(Character(co))) {
        Character(cn).log(0, "You cannot see your target.\n");
        return;
    }

    if (cn == co) {
        Character(cn).log(0, "You cannot blast yourself!\n");
        return;
    }

    if (world.chars[co].flags & CF_STONED) {
        Character(cn).log(0, "Your target is lagging. Try again later.\n");
        return;
    }

    if (!Character(cn).may_attack(Character(co), 1)) {
        chlog(cn, "Prevented from attacking %s (%d)", world.chars[co].name, co);
        return;
    }

    /* CS, 000209: Remember PvP attacks */
    Character(cn).remember_pvp(Character(co));
    if (is_exhausted(cn)) {
        return;
    }

    power = world.chars[cn].skill[SK_BLAST][5];

    power = spell_race_mod(spell_immunity(power, world.chars[co].skill[SK_IMMUN][5]), world.chars[cn].kindred);

    dam = power * 2;

    cost = dam / 8 + 5;
    if ((world.chars[cn].flags & CF_PLAYER) && (world.chars[cn].kindred & (KIN_HARAKIM | KIN_ARCHHARAKIM))) {
        cost /= 3;
    }

    if (spellcost(cn, cost)) {
        return;
    }

    if (chance(cn, 18)) {
        if (cn != co && world.chars[co].skill[SK_SENSE][5] > world.chars[cn].skill[SK_BLAST][5] + 5) {
            Character(co).log(0, "%s tried to cast blast on you but failed.\n", world.chars[cn].reference);
            if (!IS_IGNORING_SPELLS(co)) {
                Character(co).notify(NT_GOTMISS, cn, 0, 0, 0);
            }
        }
        return;
    }

    game().map.area_sound(Character(co), Character(), world.chars[co].x, world.chars[co].y, world.chars[cn].sound + 6);
    char_play_sound(co, world.chars[cn].sound + 6, -150, 0);

    chlog(cn, "Cast Blast on %s", world.chars[co].name);

    tmp = Character(co).hurt(Character(cn), dam, 1);

    if (tmp < 1) {
        Character(cn).log(0, "You cannot penetrate %s's armor.\n", world.chars[co].reference);
    } else {
        Character(cn).log(1, "You blast %s for %d HP.\n", world.chars[co].reference, tmp);
    }

    fx_add_effect(FX_EVILMAGIC, 0, world.chars[co].x, world.chars[co].y, 0);

    co_orig = co;

    dam = dam / 2 + dam / 4;

    m = world.chars[cn].x + world.chars[cn].y * MAPX;
    if ((co = world.map[m + 1].ch) != 0 && world.chars[co].attack_cn == cn && co_orig != co) {
        chlog(cn, "Cast Blast on %s", world.chars[co].name);

        tmp = Character(co).hurt(Character(cn), dam, 1);

        if (tmp < 1) {
            Character(cn).log(0, "You cannot penetrate %s's armor.\n", world.chars[co].reference);
        } else {
            Character(cn).log(1, "You blast %s for %d HP.\n", world.chars[co].reference, tmp);
        }

        fx_add_effect(FX_EVILMAGIC, 0, world.chars[co].x, world.chars[co].y, 0);
    }
    if ((co = world.map[m - 1].ch) != 0 && world.chars[co].attack_cn == cn && co_orig != co) {
        chlog(cn, "Cast Blast on %s", world.chars[co].name);

        tmp = Character(co).hurt(Character(cn), dam, 1);

        if (tmp < 1) {
            Character(cn).log(0, "You cannot penetrate %s's armor.\n", world.chars[co].reference);
        } else {
            Character(cn).log(1, "You blast %s for %d HP.\n", world.chars[co].reference, tmp);
        }

        fx_add_effect(FX_EVILMAGIC, 0, world.chars[co].x, world.chars[co].y, 0);
    }
    if ((co = world.map[m + MAPX].ch) != 0 && world.chars[co].attack_cn == cn && co_orig != co) {
        chlog(cn, "Cast Blast on %s", world.chars[co].name);

        tmp = Character(co).hurt(Character(cn), dam, 1);

        if (tmp < 1) {
            Character(cn).log(0, "You cannot penetrate %s's armor.\n", world.chars[co].reference);
        } else {
            Character(cn).log(1, "You blast %s for %d HP.\n", world.chars[co].reference, tmp);
        }

        fx_add_effect(FX_EVILMAGIC, 0, world.chars[co].x, world.chars[co].y, 0);
    }
    if ((co = world.map[m - MAPX].ch) != 0 && world.chars[co].attack_cn == cn && co_orig != co) {
        chlog(cn, "Cast Blast on %s", world.chars[co].name);

        tmp = Character(co).hurt(Character(cn), dam, 1);

        if (tmp < 1) {
            Character(cn).log(0, "You cannot penetrate %s's armor.\n", world.chars[co].reference);
        } else {
            Character(cn).log(1, "You blast %s for %d HP.\n", world.chars[co].reference, tmp);
        }

        fx_add_effect(FX_EVILMAGIC, 0, world.chars[co].x, world.chars[co].y, 0);
    }

    add_exhaust(cn, TICKS * 6);

    fx_add_effect(FX_CASTERMAGIC, 0, world.chars[cn].x, world.chars[cn].y, 0);
}

void RepairSkill::use(Character c) const
{
    int cn = c.nr();
    int in, chan, die, in2;

    if ((in = world.chars[cn].citem) == 0) {
        Character(cn).log(0, "Repair. Repair what?\n");
        return;
    }
    if (world.items[in].damage_state == 0) {
        Character(cn).log(0, "That isn't damaged.\n");
        return;
    }
    if (world.items[in].power > world.chars[cn].skill[SK_REPAIR][5] || (world.items[in].flags & IF_NOREPAIR)) {
        Character(cn).log(0, "That's too difficult for you.\n");
        return;
    }
    if ((unsigned int)world.chars[cn].a_end < world.items[in].power * 1000) {
        Character(cn).log(0, "You're too exhausted to repair that.\n");
        return;
    }
    world.chars[cn].a_end -= world.items[in].power * 1000;

    if (world.items[in].power) {
        chan = world.chars[cn].skill[SK_REPAIR][5] * 15 / world.items[in].power;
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
        in2 = Item::create(world.items[in].temp).nr();
        if (!in2) {
            Character(cn).log(0, "You failed.\n");
            return;
        }
        world.items[in].used = USE_EMPTY;
        world.chars[cn].citem = in2;
        world.items[in2].carried = cn;
        Character(cn).log(1, "Success!\n");
    } else {
        Character(cn).log(0, "You failed.\n");
        item_damage_citem(cn, 1000000); // make sure it reaches the next state
        if (die - chan > 3) {
            item_damage_citem(cn, 1000000);
        }
        if (die - chan > 6) {
            item_damage_citem(cn, 1000000);
        }
    }
    chlog(cn, "Cast Repair");
}

void RecallSpell::use(Character c) const
{
    int cn = c.nr();
    int in;

    if (is_exhausted(cn)) {
        return;
    }

    if (spellcost(cn, 15)) {
        return;
    }
    if (chance(cn, 18)) {
        return;
    }

    in = Item::create(IT_BLANK).nr();
    if (!in) {
        xlog("god_create_item failed in skill_recall");
        return;
    }

    strcpy(world.items[in].name, "Recall");
    world.items[in].flags |= IF_SPELL;
    world.items[in].sprite[1] = 90;
    world.items[in].duration = world.items[in].active = max(TICKS / 2, 60 - (world.chars[cn].skill[SK_RECALL][5] / 4));
    world.items[in].temp = SK_RECALL;
    world.items[in].power = world.chars[cn].skill[SK_RECALL][5];
    world.items[in].data[IDD_RECALL_X] = world.chars[cn].temple_x;
    world.items[in].data[IDD_RECALL_Y] = world.chars[cn].temple_y;

    if (!add_spell(cn, in)) {
        Character(cn).log(1, "Magical interference neutralised the %s's effect.\n", world.items[in].name);
        return;
    }
    chlog(cn, "Cast Recall");

    add_exhaust(cn, TICKS);

    fx_add_effect(FX_CASTERMAGIC, 0, world.chars[cn].x, world.chars[cn].y, 0);

    //      world.chars[cn].errno=ERR_SUCCESS;
}

int StunSpell::cast(Character c, Character target, int power) const
{
    int cn = c.nr();
    int co = target.nr();
    int in;

    if (world.chars[co].flags & CF_IMMORTAL) {
        return 0;
    }

    in = Item::create(IT_BLANK).nr();
    if (!in) {
        xlog("god_create_item failed in skill_stun");
        return 0;
    }

    power = spell_immunity(power, world.chars[co].skill[SK_IMMUN][5]);

    power = spell_race_mod(power, world.chars[cn].kindred);
    strcpy(world.items[in].name, "Stun");
    world.items[in].flags |= IF_SPELL;
    world.items[in].sprite[1] = 91;
    world.items[in].duration = world.items[in].active = power + TICKS;
    world.items[in].temp = SK_STUN;
    world.items[in].power = power;

    if (world.chars[co].skill[SK_SENSE][5] + 10 > power) {
        Character(co).log(1, "%s cast stun on you.\n", world.chars[cn].reference);
    } else {
        Character(co).log(0, "You have been stunned.\n");
    }
    Character(cn).log(1, "%s was stunned.\n", world.chars[co].reference);
    if (!IS_IGNORING_SPELLS(co)) {
        Character(co).notify(NT_GOTHIT, cn, 0, 0, 0);
    }
    Character(cn).notify(NT_DIDHIT, co, 0, 0, 0);
    char_play_sound(co, world.chars[cn].sound + 7, -150, 0);
    char_play_sound(cn, world.chars[cn].sound + 1, -150, 0);
    chlog(cn, "Cast Stun on %s", world.chars[co].name);
    if (!add_spell(co, in)) {
        Character(cn).log(1, "Magical interference neutralised the %s's effect.\n", world.items[in].name);
        return 0;
    }

    fx_add_effect(FX_EVILMAGIC, 0, world.chars[co].x, world.chars[co].y, 0);

    return 1;
}

void StunSpell::use(Character c) const
{
    int cn = c.nr();
    int co, m, co_orig;

    if ((co = world.chars[cn].skill_target1)) {
        ;
    } else if (world.chars[cn].attack_cn != 0) {
        co = world.chars[cn].attack_cn;
    } else {
        co = cn;
    }

    if (cn == co) {
        Character(cn).log(0, "You cannot stun yourself!\n");
        return;
    }

    if (!Character(cn).sees(Character(co))) {
        Character(cn).log(0, "You cannot see your target.\n");
        return;
    }

    /* CS, 000209: Remember PvP attacks */
    Character(cn).remember_pvp(Character(co));
    if (is_exhausted(cn)) {
        return;
    }

    if (!Character(cn).may_attack(Character(co), 1)) {
        chlog(cn, "Prevented from attacking %s (%d)", world.chars[co].name, co);
        return;
    }

    if (spellcost(cn, 20)) {
        return;
    }

    if (chance_base(cn, world.chars[cn].skill[SK_STUN][5], 12, world.chars[co].skill[SK_RESIST][5])) {
        if (cn != co && world.chars[co].skill[SK_SENSE][5] > world.chars[cn].skill[SK_STUN][5] + 5) {
            Character(co).log(0, "%s tried to cast stun on you but failed.\n", world.chars[cn].reference);
            if (!IS_IGNORING_SPELLS(co)) {
                Character(co).notify(NT_GOTMISS, cn, 0, 0, 0);
            }
        }
        return;
    }

    if (world.chars[co].flags & CF_IMMORTAL) {
        Character(cn).log(0, "You lost your focus.\n");
        return;
    }
    cast(Character(cn), Character(co), world.chars[cn].skill[SK_STUN][5]);

    co_orig = co;

    m = world.chars[cn].x + world.chars[cn].y * MAPX;
    if ((co = world.map[m + 1].ch) != 0 && world.chars[co].attack_cn == cn && co_orig != co) {
        if (world.chars[cn].skill[SK_STUN][5] + RANDOM(20) > world.chars[co].skill[SK_RESIST][5] + RANDOM(20)) {
            cast(Character(cn), Character(co), world.chars[cn].skill[SK_STUN][5]);
        }
    }
    if ((co = world.map[m - 1].ch) != 0 && world.chars[co].attack_cn == cn && co_orig != co) {
        if (world.chars[cn].skill[SK_STUN][5] + RANDOM(20) > world.chars[co].skill[SK_RESIST][5] + RANDOM(20)) {
            cast(Character(cn), Character(co), world.chars[cn].skill[SK_STUN][5]);
        }
    }
    if ((co = world.map[m + MAPX].ch) != 0 && world.chars[co].attack_cn == cn && co_orig != co) {
        if (world.chars[cn].skill[SK_STUN][5] + RANDOM(20) > world.chars[co].skill[SK_RESIST][5] + RANDOM(20)) {
            cast(Character(cn), Character(co), world.chars[cn].skill[SK_STUN][5]);
        }
    }
    if ((co = world.map[m - MAPX].ch) != 0 && world.chars[co].attack_cn == cn && co_orig != co) {
        if (world.chars[cn].skill[SK_STUN][5] + RANDOM(20) > world.chars[co].skill[SK_RESIST][5] + RANDOM(20)) {
            cast(Character(cn), Character(co), world.chars[cn].skill[SK_STUN][5]);
        }
    }

    fx_add_effect(FX_CASTERMAGIC, 0, world.chars[cn].x, world.chars[cn].y, 0);

    add_exhaust(cn, TICKS * 3);

    //      world.chars[cn].errno=ERR_SUCCESS;
}

void remove_spells(int cn)
{
    int in, n;

    for (n = 0; n < 20; n++) {
        if ((in = world.chars[cn].spell[n]) == 0) {
            continue;
        }
        world.items[in].used = USE_EMPTY;
        world.chars[cn].spell[n] = 0;
    }
    Character(cn).update();
}

void DispelSpell::use(Character c) const
{
    int cn = c.nr();
    int in, co, n, pwr = 0, nr = -1;

    if ((co = world.chars[cn].skill_target1)) {
        ;
    } else {
        co = cn;
    }

    if (!Character(cn).sees(Character(co))) {
        Character(cn).log(0, "You cannot see your target.\n");
        return;
    }

    if (is_exhausted(cn)) {
        return;
    }

    /* Try removing curse from target */
    for (n = 0; n < 20; n++) {
        if ((in = world.chars[co].spell[n]) == 0) {
            continue;
        }
        if (world.items[in].temp == SK_CURSE) {
            nr = n;
            break;
        }
    }

    /* Try dispelling self */
    if (nr == -1 && co == cn) {
        for (n = 0; n < 20; n++) {
            in = world.chars[co].spell[n];
            if (in == 0) {
                continue;
            }
            if (world.items[in].temp == SK_WIMPY) {
                continue;
            }
            nr = n;
            break;
        }
        if (n == 20) {
            Character(cn).log(0, "But you aren't spelled!\n");
            return;
        }
    }

    /* Try dispelling someone else (but not curse) */
    if (nr == -1) {
        for (n = 0; n < 20; n++) {
            in = world.chars[co].spell[n];
            if (in == 0) {
                continue;
            }
            if (world.items[in].temp == SK_WIMPY) {
                continue;
            }
            nr = n;
            break;
        }
        if (n == 20) {
            Character(cn).log(0, "%s isn't spelled!\n", world.chars[co].name);
            return;
        }
        if (!Character(cn).may_attack(Character(co), 1)) {
            chlog(cn, "Prevented from dispelling %s\n", world.chars[co].name);
            return;
        }
    }

    pwr = world.items[in].power;

    if (spellcost(cn, 25)) {
        return;
    }

    if (chance_base(cn, spell_race_mod(world.chars[cn].skill[SK_DISPEL][5], world.chars[cn].kindred), 12, pwr)) {
        if (cn != co && world.chars[co].skill[SK_SENSE][5] > world.chars[cn].skill[SK_DISPEL][5] + 5) {
            Character(co).log(0, "%s tried to cast dispel magic on you but failed.\n", world.chars[cn].reference);
        }
        return;
    }

    if ((co = world.chars[cn].skill_target1)) {
        in = world.chars[co].spell[nr];
        world.items[in].used = USE_EMPTY;
        world.chars[co].spell[nr] = 0;
        Character(co).update();
        /* CS, 000209: Remember PvP attacks */
        if (world.items[in].temp != SK_CURSE) {
            Character(cn).remember_pvp(Character(co));
        }

        if (world.chars[co].skill[SK_SENSE][5] + 10 > world.chars[cn].skill[SK_DISPEL][5]) {
            Character(co).log(1, "%s cast dispel magic on you.\n", world.chars[cn].reference);
        } else {
            Character(co).log(0, "%s has been removed.\n", world.items[in].name);
        }
        Character(cn).log(1, "Removed %s from %s.\n", world.items[in].name, world.chars[co].name);
        if (world.items[in].temp != SK_CURSE && !(world.chars[co].flags & (CF_PLAYER))) {
            if (!IS_IGNORING_SPELLS(co)) {
                Character(co).notify(NT_GOTHIT, cn, 0, 0, 0);
            }
            Character(cn).notify(NT_DIDHIT, co, 0, 0, 0);
        }
        char_play_sound(co, world.chars[cn].sound + 1, -150, 0);
        char_play_sound(cn, world.chars[cn].sound + 1, -150, 0);
        chlog(cn, "Cast Dispel on %s", world.chars[co].name);
        fx_add_effect(FX_GOODMAGIC, 0, world.chars[co].x, world.chars[co].y, 0);
    } else {
        in = world.chars[cn].spell[nr];
        world.items[in].used = USE_EMPTY;
        world.chars[cn].spell[nr] = 0;
        Character(co).update();

        Character(cn).log(1, "%s has been removed.\n", world.items[in].name);
        char_play_sound(cn, world.chars[cn].sound + 1, -150, 0);
        chlog(cn, "Cast Dispel");
        fx_add_effect(FX_GOODMAGIC, 0, world.chars[cn].x, world.chars[cn].y, 0);
    }

    add_exhaust(cn, TICKS * 2);

    fx_add_effect(FX_CASTERMAGIC, 0, world.chars[cn].x, world.chars[cn].y, 0);

    //      world.chars[cn].errno=ERR_SUCCESS;
}

void GhostSpell::use(Character c) const
{
    int cn = c.nr();
    int co, cc, n, base = 0, tmp, pts = 0, z, m, idx;

    if (IS_BUILDING(cn)) {
        Character(cn).log(0, "Not in build mode.\n");
        return;
    }

    if ((world.chars[cn].flags & CF_PLAYER) && (co = world.chars[cn].data[CHD_COMPANION])) {
        if (!IS_SANECHAR(co) || world.chars[co].data[CHD_MASTER] != cn || (world.chars[co].flags & CF_BODY) ||
            world.chars[co].used == USE_EMPTY) {
            co = 0;
        }
        if (co) {
            Character(cn).log(0, "You may not have more than one Ghost Companion (%d).\n", co);
            return;
        }
    }

    if ((co = world.chars[cn].skill_target1)) {
        ;
    } else {
        co = 0;
    }

    if (cn == co) {
        co = 0;
    }

    if (co && !Character(cn).sees(Character(co))) {
        Character(cn).log(0, "You cannot see your target.\n");
        return;
    }

    if (is_exhausted(cn)) {
        return;
    }

    if (co && !Character(cn).may_attack(Character(co), 1)) {
        chlog(cn, "Prevented from attacking %s (%d)", world.chars[co].name, co);
        return;
    }

    if (spellcost(cn, 45)) {
        return;
    }

    /* CS, 000109: No GC in Gatekeeper's room */
    if (world.chars[cn].x >= 39 && world.chars[cn].x <= 47 && world.chars[cn].y >= 594 && world.chars[cn].y <= 601) {
        Character(cn).log(0, "You must fight this battle alone.\n");
        return;
    }

    if (chance(cn, 15)) {
        if (co && cn != co && world.chars[co].skill[SK_SENSE][5] > world.chars[cn].skill[SK_GHOST][5] + 5) {
            Character(co).log(0, "%s tried to cast ghost companion on you but failed.\n", world.chars[cn].reference);
            if (!IS_IGNORING_SPELLS(co)) {
                Character(co).notify(NT_GOTMISS, cn, 0, 0, 0);
            }
        }
        return;
    }

    cc = Character::create(CT_COMPANION, 1).nr();
    if (!Character(cc).place_near(world.chars[cn].x, world.chars[cn].y)) {
        world.chars[cc].used = USE_EMPTY;
        Character(cn).log(0, "The ghost companion could not materialize.\n");
        return;
    }

    if (co) {
        if (!IS_IGNORING_SPELLS(co)) {
            Character(co).notify(NT_GOTHIT, cn, 0, 0, 0);
        }
        Character(cn).notify(NT_DIDHIT, co, 0, 0, 0);
    }

    if (world.chars[cn].flags & CF_PLAYER) {
        world.chars[cn].data[CHD_COMPANION] = cc;
    }

    base = (world.chars[cn].skill[SK_GHOST][5] * 4) / 11;

    base = spell_race_mod(base, world.chars[cn].kindred);

    world.chars[cc].data[NPD_RESTPOS] = 0;        // "reset experience earned" (sic: that counter is NPD_EXP)
    world.chars[cc].data[CHD_GROUP] = 65536 + cn; // set group
    world.chars[cc].kindred &= ~(KIN_MONSTER);

    if (co) {
        world.chars[cc].attack_cn = co;
        idx = co | (Character(co).identity() << 16);
        world.chars[cc].data[CHD_ENEMY1ST] = idx; // add enemy to kill list
    }
    world.chars[cc].data[CHD_MASTER] = cn;
    world.chars[cc].data[NPD_FOLLOW] = cn;
    if (world.chars[cn].flags & CF_PLAYER) {
        world.chars[cc].data[CHD_COMPANION] = 0; // player GCs stay forever
    } else {
        world.chars[cc].data[CHD_COMPANION] = world.globals->ticker + TICKS * 60 * 5; // NPC GCs stay only for 5 minutes
    }
    world.chars[cc].data[NPD_NOSEEMASTER] = world.globals->ticker + COMPANION_TIMEOUT;

    strcpy(world.chars[cc].text[0], "#14#Yes! %s buys the farm!");
    strcpy(world.chars[cc].text[1], "#13#Yahoo! An enemy! Prepare to die, %s!");
    strcpy(world.chars[cc].text[3], "My successor will avenge me, %s!");
    world.chars[cc].data[CHD_TALKATIVE] = world.char_templates[CT_COMPANION].data[CHD_TALKATIVE];

    world.chars[cc].data[NPD_DEATHTALK] = 33;

    for (n = 0; n < 5; n++) {
        tmp = base;
        tmp = tmp * 3 / max(1, world.chars[cc].attrib[n][3]);
        world.chars[cc].attrib[n][0] = max(10, min(world.chars[cc].attrib[n][2], tmp));
    }

    for (n = 0; n < 50; n++) {
        tmp = base;
        tmp = tmp * 3 / max(1, world.chars[cc].skill[n][3]);
        if (world.chars[cc].skill[n][2]) {
            world.chars[cc].skill[n][0] = min(world.chars[cc].skill[n][2], tmp);
        }
    }

    world.chars[cc].hp[0] = max(50, min(world.chars[cc].hp[2], base * 5));
    world.chars[cc].end[0] = max(50, min(world.chars[cc].end[2], base * 5));
    world.chars[cc].mana[0] = 0;

    // calculate experience
    for (z = 0; z < 5; z++) {
        for (m = 10; m < world.chars[cc].attrib[z][0]; m++) {
            pts += RaiseCost::attrib(m, 3);
        }
    }

    for (m = 50; m < world.chars[cc].hp[0]; m++) {
        pts += RaiseCost::hp(m, 3);
    }

    for (m = 50; m < world.chars[cc].end[0]; m++) {
        pts += RaiseCost::end(m, 2);
    }

    for (m = 50; m < world.chars[cc].mana[0]; m++) {
        pts += RaiseCost::mana(m, 3);
    }

    for (z = 0; z < 50; z++) {
        for (m = 1; m < world.chars[cc].skill[z][0]; m++) {
            pts += RaiseCost::skill(m, 2);
        }
    }

    world.chars[cc].points_tot = pts;
    world.chars[cc].gold = 0;
    world.chars[cc].a_hp = 999999;
    world.chars[cc].a_end = 999999;
    world.chars[cc].a_mana = 999999;

    world.chars[cc].alignment = world.chars[cn].alignment / 2;

    if (world.chars[cc].attrib[AT_AGIL][0] >= 90 && world.chars[cc].attrib[AT_STREN][0] >= 90) // titanium
    {
        world.chars[cc].armor_bonus = 48 + 32;
        world.chars[cc].weapon_bonus = 40 + 32;
    } else if (world.chars[cc].attrib[AT_AGIL][0] >= 72 && world.chars[cc].attrib[AT_STREN][0] >= 72) //crystal
    {
        world.chars[cc].armor_bonus = 36 + 28;
        world.chars[cc].weapon_bonus = 32 + 28;
    } else if (world.chars[cc].attrib[AT_AGIL][0] >= 40 && world.chars[cc].attrib[AT_STREN][0] >= 40) //gold
    {
        world.chars[cc].armor_bonus = 30 + 24;
        world.chars[cc].weapon_bonus = 24 + 24;
    } else if (world.chars[cc].attrib[AT_AGIL][0] >= 24 && world.chars[cc].attrib[AT_STREN][0] >= 24) //steel
    {
        world.chars[cc].armor_bonus = 24 + 20;
        world.chars[cc].weapon_bonus = 16 + 20;
    } else if (world.chars[cc].attrib[AT_AGIL][0] >= 16 && world.chars[cc].attrib[AT_STREN][0] >= 16) //bronze
    {
        world.chars[cc].armor_bonus = 18 + 16;
        world.chars[cc].weapon_bonus = 8 + 16;
    } else if (world.chars[cc].attrib[AT_AGIL][0] >= 12 && world.chars[cc].attrib[AT_STREN][0] >= 12) //leather
    {
        world.chars[cc].armor_bonus = 12 + 12;
        world.chars[cc].weapon_bonus = 8 + 12;
    } else if (world.chars[cc].attrib[AT_AGIL][0] >= 10 && world.chars[cc].attrib[AT_STREN][0] >= 10) //cloth
    {
        world.chars[cc].armor_bonus = 6 + 8;
        world.chars[cc].weapon_bonus = 8 + 8;
    }

    xlog("Created %s (%d) with base %d as Ghost Companion for %s", world.chars[cc].name, cc, base,
         world.chars[cn].reference);

    /* CS, 000109: Less chatty GC */
    if (co) {
        do_sayx(cc, world.chars[cc].text[1], world.chars[co].name);
    } else if (Character(cc).rank() < 6) // GC not yet Master Sergeant
    {
        do_sayx(cc,
                "I shall defend you and obey your commands, %s. "
                "I will WAIT, FOLLOW , be QUIET or ATTACK for you and tell you WHAT TIME. "
                "You may also command me to TRANSFER my experience to you, though I'd rather you didn't.",
                world.chars[cn].name);
    } else {
        do_sayx(cc, "Thank you for creating me, %s!", world.chars[cn].name);
    }

    Character(cc).update();

    add_exhaust(cn, TICKS * 4);

    fx_add_effect(FX_GOODMAGIC, 0, world.chars[cc].x, world.chars[cc].y, 0);
    fx_add_effect(FX_CASTERMAGIC, 0, world.chars[cn].x, world.chars[cn].y, 0);

    return;
}

int is_facing(int cn, int co)
{
    int ok = 0;

    switch (world.chars[cn].dir) {
    case DX_RIGHT:
        if (world.chars[cn].x + 1 == world.chars[co].x && world.chars[cn].y == world.chars[co].y) {
            ok = 1;
        }
        break;
    case DX_LEFT:
        if (world.chars[cn].x - 1 == world.chars[co].x && world.chars[cn].y == world.chars[co].y) {
            ok = 1;
        }
        break;
    case DX_UP:
        if (world.chars[cn].x == world.chars[co].x && world.chars[cn].y - 1 == world.chars[co].y) {
            ok = 1;
        }
        break;
    case DX_DOWN:
        if (world.chars[cn].x == world.chars[co].x && world.chars[cn].y + 1 == world.chars[co].y) {
            ok = 1;
        }
        break;
    default:
        break;
    }

    return ok;
}

int is_back(int cn, int co)
{
    int ok = 0;

    switch (world.chars[cn].dir) {
    case DX_LEFT:
        if (world.chars[cn].x + 1 == world.chars[co].x && world.chars[cn].y == world.chars[co].y) {
            ok = 1;
        }
        break;
    case DX_RIGHT:
        if (world.chars[cn].x - 1 == world.chars[co].x && world.chars[cn].y == world.chars[co].y) {
            ok = 1;
        }
        break;
    case DX_DOWN:
        if (world.chars[cn].x == world.chars[co].x && world.chars[cn].y - 1 == world.chars[co].y) {
            ok = 1;
        }
        break;
    case DX_UP:
        if (world.chars[cn].x == world.chars[co].x && world.chars[cn].y + 1 == world.chars[co].y) {
            ok = 1;
        }
        break;
    default:
        break;
    }

    return ok;
}

/*void skill_bash(int cn)
   {
        int co,dam;

        if ((co=world.chars[cn].attack_cn)==0) {
                Character(cn).log(0, "But you're not fighting anybody!\n");
                return;
        }

        if (!is_facing(cn,co)) {
                Character(cn).log(0, "You must be facing your enemy!\n");
                return;
        }

        dam=world.chars[cn].skill[SK_BASH][5]*250;

        if (world.chars[cn].a_end<dam) {
                Character(cn).log(0, "You're too exhausted to do that!\n");
                return;
        }
        world.chars[cn].a_end-=dam;

        if (world.chars[cn].skill[SK_BASH][5]<world.chars[co].attrib[AT_AGIL][5]+RANDOM(20)) {
                Character(cn).log(0, "%s evades your bash. You lose your balance.\n", world.chars[co].reference);
                world.chars[cn].a_end-=dam*5;
                if (world.chars[cn].a_end<1000) world.chars[cn].a_end=1000;
        } else {
                Character(cn).log(1, "%s falls and loses %d Endurance.\n", world.chars[co].reference, dam/100);
                Character(co).log(0, "%s bashes you. You fall and lose %d Endurance.\n", world.chars[cn].reference, dam/100);
                world.chars[co].a_end-=dam*10;
                if (world.chars[co].a_end<1000) world.chars[co].a_end=1000;
        }
   }*/

void nomagic(int cn)
{
    Character(cn).log(0, "Your magic fails. You seem to be unable to cast spells.\n");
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

void skill_driver(int cn, int nr)
{
    const Ability *a;

    //      world.chars[cn].errno=ERR_FAILED;        // will be overriden later if another result is desired

    if (!world.chars[cn].skill[nr][0]) {
        Character(cn).log(0, "You cannot use this skill/spell.\n");
        return;
    }

    a = ability(nr);
    if (!a) {
        Character(cn).log(0, "You cannot use this skill/spell.\n");
        return;
    }
    if (a->magic() && (world.chars[cn].flags & CF_NOMAGIC)) {
        nomagic(cn);
        return;
    }
    a->use(Character(cn));
}
