/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

 **************************************************************************/

/*
 * The good spells on oneself or a chosen target: Light, Protect, Enhance
 * Weapon, Bless, Magic Shield (BuffSpell: a spell item from a BuffRow) and
 * Heal. Their use() is TargetedSpell's, from a UseRow; skill_driver.cpp's
 * table points to them (abilities.h).
 */
#include "core/server.h"
#include "core/helper.h"
#include "game/skills/ability.h"
#include "app/game.h"
#include "app/game_log.h"
#include "game/effect_kind.h"
#include "game/skills/spell_steps.h"
#include "game/skills/abilities.h"

namespace {

/* what a good spell tells the target, the caster and the log (texts
   with %s take the caster's reference (cast_on_you) or the target's name) */
struct GoodTexts {
    const char *cast_on_you; /* to a target who senses the caster */
    const char *felt;        /* to a target who doesn't, and to a caster on himself */
    int felt_level;          /* the log level of felt for another target */
    const char *seen;        /* to the caster (or the area) about another target */
    bool seen_by_area;       /* seen goes to everyone around the target, not the caster */
    const char *chlog_on;    /* the caster's chlog line casting on another */
    const char *chlog_self;  /* ... on himself (players only) */
};

/* a spell that puts a spell item on its target: what tells one from another */
struct BuffRow {
    int sk;                /* the skill, and the spell item's temp */
    const char *item_name; /* the spell item's name */
    const char *where;     /* named in the log when no item could be made */
    int sprite;            /* the spell item's sprite[1] */
    bool capped;           /* weakened to what the target can bear (spellpower) */
    /* sets what the spell gives (stat, duration, power) on the item from the
       caster's power; returns the power the target's Sense is held against */
    int (*fill)(Item it, Character c, int power);
    GoodTexts texts;
};

/* whom a targeted spell goes to */
enum class Aim {
    self,     /* the caster */
    any,      /* the chosen target (skill_target1), else the caster */
    friendly, /* the same, but the caster instead of anyone not a player or
                 the caster's own ghost companion (player_or_ghost) */
};

/* how a targeted spell is used: what tells one from another */
struct UseRow {
    int sk; /* the skill: its level is the power */
    Aim aim;
    int cost;                /* mana */
    int exhaust;             /* ticks of exhaustion after it */
    const char *failed_seen; /* to a target who senses a failed cast ("%s": the caster) */
};

/* a spell on oneself or a chosen target: use() goes the same way for all
   (opening, target, sight, exhaustion, mana, focus, cast, exhaustion) */
class TargetedSpell : public Spell {
  public:
    constexpr explicit TargetedSpell(const UseRow &use) : use_(use)
    {}
    void use(Character c) const final;

  protected:
    /* before anything else; false: c doesn't cast (it says why, if at all) */
    virtual bool opening(Character c) const
    {
        return true;
    }

  private:
    const UseRow &use_;
};

/* the buffs: the item from a row (BuffRow) */
class BuffSpell : public TargetedSpell {
  public:
    constexpr BuffSpell(const UseRow &use, const BuffRow &row) : TargetedSpell(use), row_(row)
    {}
    int cast(Character c, Character target, int power) const override;

  private:
    const BuffRow &row_;
};

/* a player casting it counts as talking (the flood check) */
class LightSpell final : public BuffSpell {
  public:
    using BuffSpell::BuffSpell;

  protected:
    bool opening(Character c) const override;
};

/* without the skill (an item gave it, now gone), nothing happens, silently */
class ProtectSpell final : public BuffSpell {
  public:
    using BuffSpell::BuffSpell;

  protected:
    bool opening(Character c) const override;
};

class HealSpell final : public TargetedSpell {
  public:
    using TargetedSpell::TargetedSpell;
    int cast(Character c, Character target, int power) const override;
};

} // namespace

void TargetedSpell::use(Character c) const
{
    if (!opening(c)) {
        return;
    }

    Character target = c;
    if (use_.aim != Aim::self) {
        target = Character(c->skill_target1);
        if (!target) {
            target = c;
        }

        if (!c.sees(target)) {
            c.log(0, "You cannot see your target.\n");
            return;
        }
    }

    if (is_exhausted(c)) {
        return;
    }

    if (use_.aim == Aim::friendly && !c.player_or_ghost(target)) {
        c.log(0, "Changed target of spell from %s to %s.\n", target->name, c->name);
        target = c;
    }

    if (spellcost(c, use_.cost)) {
        return;
    }
    if (chance(c, 18)) {
        if (c != target && target->skill[SK_SENSE][ST_TOTAL] > c->skill[use_.sk][ST_TOTAL] + 5) {
            target.log(1, use_.failed_seen, c->reference);
        }
        return;
    }

    cast(c, target, c->skill[use_.sk][ST_TOTAL]);

    add_exhaust(c, use_.exhaust);
}

bool LightSpell::opening(Character c) const
{
    if (c.is_player()) {
        c->data[CHD_SAYCOUNT] += CNTSAY;
        if (c.data(CHD_SAYCOUNT) > MAXSAY) {
            c.log(0, "Oops, you're a bit too fast for me!\n");
            return false;
        }
    }
    return true;
}

bool ProtectSpell::opening(Character c) const
{
    return c->skill[SK_PROTECT][ST_TOTAL] != 0;
}

/* power, weakened to what target can bear (spellpower), saying so */
static int capped_power(Character c, Character target, int power)
{
    int tmp;

    if (power > (tmp = spellpower(target))) {
        if (c != target) {
            c.log(1, "Seeing that %s is not powerful enough for your spell, you reduced its strength.\n",
                  target->reference);
        } else {
            c.log(1, "You are not powerful enough to use the full strength of this spell.\n");
        }
        power = tmp;
    }
    return power;
}

/* a good spell on target: give(who) puts it on (false: it didn't take),
   then the target, the caster and the log are told; 1 = it took */
template <class Give> static int tell_good(Character c, Character target, int power, const GoodTexts &t, Give give)
{
    if (c != target) {
        if (!give(target)) {
            return 0;
        }
        if (target->skill[SK_SENSE][ST_TOTAL] + 10 > power) {
            target.log(1, t.cast_on_you, c->reference);
        } else {
            target.log(t.felt_level, "%s", t.felt);
        }
        if (t.seen_by_area) {
            game().map.area_log(target, Character(), target->x, target->y, 2, t.seen, target->name);
        } else {
            c.log(1, t.seen, target->name);
        }
        target.hear_sound(c.sound_of(SND_CAST));
        c.hear_sound(c.sound_of(SND_CAST));
        chlog(c.nr(), t.chlog_on, target->name);
        target.show_effect(FX_GOODMAGIC);
    } else {
        if (!give(c)) {
            return 0;
        }
        c.log(1, "%s", t.felt);
        c.hear_sound(c.sound_of(SND_CAST));
        if (c.is_player()) {
            chlog(c.nr(), "%s", t.chlog_self);
        }
        c.show_effect(FX_GOODMAGIC);
    }

    c.show_effect(FX_CASTERMAGIC);

    return 1;
}

int BuffSpell::cast(Character c, Character target, int power) const
{
    Item spell_item = Item::create_or_log(IT_BLANK, row_.where);
    if (!spell_item) {
        return 0;
    }

    if (row_.capped) {
        power = capped_power(c, target, power);
    }

    copy_text(spell_item->name, row_.item_name);
    spell_item->flags |= IF_SPELL;
    spell_item->sprite[1] = row_.sprite;
    spell_item->temp = row_.sk;
    power = row_.fill(spell_item, c, power);

    return tell_good(c, target, power, row_.texts, [&](Character who) {
        if (!who.add_spell(spell_item)) {
            c.log(1, "Magical interference neutralised the %s's effect.\n", spell_item->name);
            return false;
        }
        return true;
    });
}

namespace {

int fill_light(Item it, Character c, int power)
{
    power = spell_race_mod(power, c->kindred);
    it->light[1] = min(250, power * 4);
    it->duration = it->active = minutes(30);
    it->power = power;
    return power;
}

int fill_protect(Item it, Character c, int power)
{
    power = spell_race_mod(power, c->kindred);
    it->armor[1] = power / 4 + 4;
    it->duration = it->active = minutes(10);
    it->power = power;
    return power;
}

int fill_enhance(Item it, Character c, int power)
{
    power = spell_race_mod(power, c->kindred);
    it->weapon[1] = power / 4 + 4;
    it->duration = it->active = minutes(10);
    it->power = power;
    return power;
}

int fill_bless(Item it, Character c, int power)
{
    power = spell_race_mod(power, c->kindred);
    for (int n = 0; n < MAXATTRIB; n++) {
        it->attrib[n][IB_ACTIVE] = power / 5 + 3;
    }
    it->duration = it->active = minutes(10);
    it->power = power;
    return power;
}

/* the shield lasts by power (race and moon change that), and is as strong
   as it lasts; the target's Sense is held against the caster's power */
int fill_magic_shield(Item it, Character c, int power)
{
    it->duration = it->active = spell_race_mod(power * 256, c->kindred);
    it->armor[1] = it->active / 1024 + 1;
    it->power = it->active / 256;
    return power;
}

constexpr BuffRow light_row{SK_LIGHT,
                            "Light",
                            "skill_light",
                            85,
                            false,
                            fill_light,
                            {"%s cast light on you.\n", "You start to emit light.\n", 1, "%s starts to emit light.\n",
                             true, "Cast Light on %s", "Cast Light"}};
constexpr BuffRow protect_row{SK_PROTECT,
                              "Protection",
                              "skill_protect",
                              86,
                              true,
                              fill_protect,
                              {"%s cast protect on you.\n", "You feel protected.\n", 0, "%s is now protected.\n", false,
                               "Cast Protect on %s", "Cast Protect"}};
constexpr BuffRow enhance_row{SK_ENHANCE,
                              "Enhance Weapon",
                              "skill_enhance",
                              87,
                              true,
                              fill_enhance,
                              {"%s cast enhance weapon on you.\n", "Your weapon feels stronger.\n", 0,
                               "%s's weapon is now stronger.\n", false, "Cast Enhance on %s", "Cast Enhance"}};
constexpr BuffRow bless_row{SK_BLESS,
                            "Bless",
                            "skill_bless",
                            88,
                            true,
                            fill_bless,
                            {"%s cast bless on you.\n", "You have been blessed.\n", 0, "%s was blessed.\n", false,
                             "Cast Bless on %s", "Cast Bless"}};
constexpr BuffRow magic_shield_row{SK_MSHIELD,
                                   "Magic Shield",
                                   "skill_mshield",
                                   95,
                                   false,
                                   fill_magic_shield,
                                   {"%s cast magic shield on you.\n", "Magic Shield active!\n", 0,
                                    "%s's Magic Shield activated.\n", false, "Cast Magic Shield on %s",
                                    "Cast Magic Shield"}};

constexpr UseRow light_use{SK_LIGHT, Aim::any, 5, TICKS / 4, "%s tried to cast light on you but failed.\n"};
constexpr UseRow protect_use{SK_PROTECT, Aim::friendly, 15, TICKS / 2, "%s tried to cast protect on you but failed.\n"};
constexpr UseRow enhance_use{SK_ENHANCE, Aim::friendly, 15, TICKS / 2,
                             "%s tried to cast enhance weapon on you but failed.\n"};
constexpr UseRow bless_use{SK_BLESS, Aim::friendly, 35, TICKS, "%s tried to cast bless on you but failed.\n"};
constexpr UseRow magic_shield_use{SK_MSHIELD, Aim::self, 25, seconds(3), nullptr};
constexpr UseRow heal_use{SK_HEAL, Aim::friendly, 25, seconds(2), "%s tried to cast heal on you but failed.\n"};

constexpr GoodTexts heal_texts{"%s cast heal on you.\n",
                               "You have been healed.\n",
                               0,
                               "%s was healed.\n",
                               false,
                               "Cast Heal on %s",
                               "Cast Heal"};

} // namespace

/* healing another is changed by race and moon, healing oneself isn't */
int HealSpell::cast(Character c, Character target, int power) const
{
    return tell_good(c, target, power, heal_texts, [&](Character who) {
        if (who != c) {
            who->a_hp += spell_race_mod(power * 2500, c->kindred);
        } else {
            who->a_hp += power * 2500;
        }
        if (target->a_hp > to_milli(target->hp[ST_TOTAL])) {
            target->a_hp = to_milli(target->hp[ST_TOTAL]);
        }
        return true;
    });
}

namespace {

const LightSpell light{light_use, light_row};
const ProtectSpell protect{protect_use, protect_row};
const BuffSpell enhance{enhance_use, enhance_row};
const BuffSpell bless{bless_use, bless_row};
const BuffSpell magic_shield{magic_shield_use, magic_shield_row};
const HealSpell heal{heal_use};

} // namespace

const Ability &light_spell = light;
const Ability &protect_spell = protect;
const Ability &enhance_spell = enhance;
const Ability &bless_spell = bless;
const Ability &magic_shield_spell = magic_shield;
const Ability &heal_spell = heal;
