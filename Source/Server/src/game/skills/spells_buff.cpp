/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

 **************************************************************************/

/*
 * The good spells on oneself or a chosen target: Light, Protect, Enhance
 * Weapon, Bless, Magic Shield (BuffSpell: they put a spell item on the
 * target) and Heal. TargetedSpell::use() and BuffSpell::cast() go the same
 * way for all; each spell's class says what differs by overriding their
 * virtual methods. skill_driver.cpp's table points to them (abilities.h).
 */
#include "core/server.h"
#include "game/effect_kind.h"
#include "core/helper.h"
#include "app/game_log.h"
#include "game/skills/spell_steps.h"
#include "game/skills/abilities.h"

namespace {

/* whom a targeted spell goes to */
enum class Aim {
    self,     /* the caster */
    any,      /* the chosen target (skill_target1), else the caster */
    friendly, /* the same, but the caster instead of anyone not a player or
                 the caster's own ghost companion (player_or_ghost) */
};

/* a good spell on oneself or a chosen target: use() goes the same way for
   all (opening, target, sight, exhaustion, mana, focus, cast, exhaustion),
   cast() tells the target, the caster and the log with tell_good() */
class TargetedSpell : public Spell {
  public:
    void use(Character c) const final;

  protected:
    /* the skill: its level is the power */
    virtual int skill() const = 0;
    virtual Aim aim() const
    {
        return Aim::friendly;
    }
    /* mana */
    virtual int cost() const = 0;
    /* ticks of exhaustion after it */
    virtual int exhaust() const = 0;
    /* before anything else; false: c doesn't cast (it says why, if at all) */
    virtual bool opening(Character c) const
    {
        return true;
    }

    /* the texts; "%s" is the caster's reference in failed_seen and
       cast_on_you, the target's name in seen and chlog_on */
    /* to a target who senses a failed cast */
    virtual const char *failed_seen() const = 0;
    /* to a target who senses the caster */
    virtual const char *cast_on_you() const = 0;
    /* to a target who doesn't, and to a caster on himself */
    virtual const char *felt() const = 0;
    /* the log level of felt for another target */
    virtual int felt_level() const
    {
        return 0;
    }
    /* to the caster (or the area) about another target */
    virtual const char *seen() const = 0;
    /* seen goes to everyone around the target, not the caster */
    virtual bool seen_by_area() const
    {
        return false;
    }
    /* the caster's chlog line casting on another, and on himself (players only) */
    virtual const char *chlog_on() const = 0;
    virtual const char *chlog_self() const = 0;

    /* the spell on target: give(who) puts it on (false: it didn't take),
       then the target, the caster and the log are told; 1 = it took */
    template <class Give> int tell_good(Character c, Character target, int power, Give give) const;
};

/* a good spell that puts a spell item on its target */
class BuffSpell : public TargetedSpell {
  public:
    int cast(Character c, Character target, int power) const final;

  protected:
    /* the spell item's name and sprite[1] */
    virtual const char *item_name() const = 0;
    virtual int sprite() const = 0;
    /* named in the log when no item could be made */
    virtual const char *where() const = 0;
    /* weakened to what the target can bear (spellpower) */
    virtual bool capped() const
    {
        return true;
    }
    /* how long it lasts */
    virtual int duration() const
    {
        return minutes(10);
    }
    /* what it gives, on the item, at this power */
    virtual void apply(Item it, int power) const = 0;
    /* the item's power, duration and what it gives from the caster's power
       (race and moon change it); returns the power the target's Sense is
       held against */
    virtual int fill(Item it, Character c, int power) const;
};

/* a player casting it counts as talking (the flood check) */
class LightSpell final : public BuffSpell {
  protected:
    int skill() const override
    {
        return SK_LIGHT;
    }
    Aim aim() const override
    {
        return Aim::any;
    }
    int cost() const override
    {
        return 5;
    }
    int exhaust() const override
    {
        return TICKS / 4;
    }
    bool opening(Character c) const override;
    const char *failed_seen() const override
    {
        return "%s tried to cast light on you but failed.\n";
    }
    const char *cast_on_you() const override
    {
        return "%s cast light on you.\n";
    }
    const char *felt() const override
    {
        return "You start to emit light.\n";
    }
    int felt_level() const override
    {
        return 1;
    }
    const char *seen() const override
    {
        return "%s starts to emit light.\n";
    }
    bool seen_by_area() const override
    {
        return true;
    }
    const char *chlog_on() const override
    {
        return "Cast Light on %s";
    }
    const char *chlog_self() const override
    {
        return "Cast Light";
    }
    const char *item_name() const override
    {
        return "Light";
    }
    int sprite() const override
    {
        return 85;
    }
    const char *where() const override
    {
        return "skill_light";
    }
    bool capped() const override
    {
        return false;
    }
    int duration() const override
    {
        return minutes(30);
    }
    void apply(Item it, int power) const override
    {
        it->light[1] = min(250, power * 4);
    }
};

/* without the skill (an item gave it, now gone), nothing happens, silently */
class ProtectSpell final : public BuffSpell {
  protected:
    int skill() const override
    {
        return SK_PROTECT;
    }
    int cost() const override
    {
        return 15;
    }
    int exhaust() const override
    {
        return TICKS / 2;
    }
    bool opening(Character c) const override
    {
        return c->skill[SK_PROTECT][ST_TOTAL] != 0;
    }
    const char *failed_seen() const override
    {
        return "%s tried to cast protect on you but failed.\n";
    }
    const char *cast_on_you() const override
    {
        return "%s cast protect on you.\n";
    }
    const char *felt() const override
    {
        return "You feel protected.\n";
    }
    const char *seen() const override
    {
        return "%s is now protected.\n";
    }
    const char *chlog_on() const override
    {
        return "Cast Protect on %s";
    }
    const char *chlog_self() const override
    {
        return "Cast Protect";
    }
    const char *item_name() const override
    {
        return "Protection";
    }
    int sprite() const override
    {
        return 86;
    }
    const char *where() const override
    {
        return "skill_protect";
    }
    void apply(Item it, int power) const override
    {
        it->armor[1] = power / 4 + 4;
    }
};

class EnhanceSpell final : public BuffSpell {
  protected:
    int skill() const override
    {
        return SK_ENHANCE;
    }
    int cost() const override
    {
        return 15;
    }
    int exhaust() const override
    {
        return TICKS / 2;
    }
    const char *failed_seen() const override
    {
        return "%s tried to cast enhance weapon on you but failed.\n";
    }
    const char *cast_on_you() const override
    {
        return "%s cast enhance weapon on you.\n";
    }
    const char *felt() const override
    {
        return "Your weapon feels stronger.\n";
    }
    const char *seen() const override
    {
        return "%s's weapon is now stronger.\n";
    }
    const char *chlog_on() const override
    {
        return "Cast Enhance on %s";
    }
    const char *chlog_self() const override
    {
        return "Cast Enhance";
    }
    const char *item_name() const override
    {
        return "Enhance Weapon";
    }
    int sprite() const override
    {
        return 87;
    }
    const char *where() const override
    {
        return "skill_enhance";
    }
    void apply(Item it, int power) const override
    {
        it->weapon[1] = power / 4 + 4;
    }
};

class BlessSpell final : public BuffSpell {
  protected:
    int skill() const override
    {
        return SK_BLESS;
    }
    int cost() const override
    {
        return 35;
    }
    int exhaust() const override
    {
        return TICKS;
    }
    const char *failed_seen() const override
    {
        return "%s tried to cast bless on you but failed.\n";
    }
    const char *cast_on_you() const override
    {
        return "%s cast bless on you.\n";
    }
    const char *felt() const override
    {
        return "You have been blessed.\n";
    }
    const char *seen() const override
    {
        return "%s was blessed.\n";
    }
    const char *chlog_on() const override
    {
        return "Cast Bless on %s";
    }
    const char *chlog_self() const override
    {
        return "Cast Bless";
    }
    const char *item_name() const override
    {
        return "Bless";
    }
    int sprite() const override
    {
        return 88;
    }
    const char *where() const override
    {
        return "skill_bless";
    }
    void apply(Item it, int power) const override;
};

/* only on oneself; it lasts by power (race and moon change that) and is as
   strong as it lasts; the target's Sense is held against the caster's power */
class MagicShieldSpell final : public BuffSpell {
  protected:
    int skill() const override
    {
        return SK_MSHIELD;
    }
    Aim aim() const override
    {
        return Aim::self;
    }
    int cost() const override
    {
        return 25;
    }
    int exhaust() const override
    {
        return seconds(3);
    }
    const char *failed_seen() const override
    {
        return nullptr;
    } /* never: only on oneself */
    const char *cast_on_you() const override
    {
        return "%s cast magic shield on you.\n";
    }
    const char *felt() const override
    {
        return "Magic Shield active!\n";
    }
    const char *seen() const override
    {
        return "%s's Magic Shield activated.\n";
    }
    const char *chlog_on() const override
    {
        return "Cast Magic Shield on %s";
    }
    const char *chlog_self() const override
    {
        return "Cast Magic Shield";
    }
    const char *item_name() const override
    {
        return "Magic Shield";
    }
    int sprite() const override
    {
        return 95;
    }
    const char *where() const override
    {
        return "skill_mshield";
    }
    bool capped() const override
    {
        return false;
    }
    void apply(Item it, int power) const override
    {
        it->armor[1] = it->active / 1024 + 1;
    }
    int fill(Item it, Character c, int power) const override;
};

/* healing another is changed by race and moon, healing oneself isn't */
class HealSpell final : public TargetedSpell {
  public:
    int cast(Character c, Character target, int power) const override;

  protected:
    int skill() const override
    {
        return SK_HEAL;
    }
    int cost() const override
    {
        return 25;
    }
    int exhaust() const override
    {
        return seconds(2);
    }
    const char *failed_seen() const override
    {
        return "%s tried to cast heal on you but failed.\n";
    }
    const char *cast_on_you() const override
    {
        return "%s cast heal on you.\n";
    }
    const char *felt() const override
    {
        return "You have been healed.\n";
    }
    const char *seen() const override
    {
        return "%s was healed.\n";
    }
    const char *chlog_on() const override
    {
        return "Cast Heal on %s";
    }
    const char *chlog_self() const override
    {
        return "Cast Heal";
    }
};

} // namespace

void TargetedSpell::use(Character c) const
{
    if (!opening(c)) {
        return;
    }

    Character target = c;
    if (aim() != Aim::self) {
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

    if (aim() == Aim::friendly && !c.player_or_ghost(target)) {
        c.log(0, "Changed target of spell from %s to %s.\n", target->name, c->name);
        target = c;
    }

    if (spellcost(c, cost())) {
        return;
    }
    if (chance(c, 18)) {
        if (c != target && target->skill[SK_SENSE][ST_TOTAL] > c->skill[skill()][ST_TOTAL] + 5) {
            target.log(1, failed_seen(), c->reference);
        }
        return;
    }

    cast(c, target, c->skill[skill()][ST_TOTAL]);

    add_exhaust(c, exhaust());
}

template <class Give> int TargetedSpell::tell_good(Character c, Character target, int power, Give give) const
{
    if (c != target) {
        if (!give(target)) {
            return 0;
        }
        if (target->skill[SK_SENSE][ST_TOTAL] + 10 > power) {
            target.log(1, cast_on_you(), c->reference);
        } else {
            target.log(felt_level(), "%s", felt());
        }
        if (seen_by_area()) {
            game().map.area_log(target, Character(), target->x, target->y, 2, seen(), target->name);
        } else {
            c.log(1, seen(), target->name);
        }
        target.hear_sound(c.sound_of(SND_CAST));
        c.hear_sound(c.sound_of(SND_CAST));
        chlog(c.nr(), chlog_on(), target->name);
        target.show_effect(FX_GOODMAGIC);
    } else {
        if (!give(c)) {
            return 0;
        }
        c.log(1, "%s", felt());
        c.hear_sound(c.sound_of(SND_CAST));
        if (c.is_player()) {
            chlog(c.nr(), "%s", chlog_self());
        }
        c.show_effect(FX_GOODMAGIC);
    }

    c.show_effect(FX_CASTERMAGIC);

    return 1;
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

int BuffSpell::cast(Character c, Character target, int power) const
{
    Item spell_item = Item::create_or_log(IT_BLANK, where());
    if (!spell_item) {
        return 0;
    }

    if (capped()) {
        power = capped_power(c, target, power);
    }

    copy_text(spell_item->name, item_name());
    spell_item->flags |= IF_SPELL;
    spell_item->sprite[1] = sprite();
    spell_item->temp = skill();
    power = fill(spell_item, c, power);

    return tell_good(c, target, power, [&](Character who) {
        if (!who.add_spell(spell_item)) {
            c.log(1, "Magical interference neutralised the %s's effect.\n", spell_item->name);
            return false;
        }
        return true;
    });
}

int BuffSpell::fill(Item it, Character c, int power) const
{
    power = spell_race_mod(power, c->kindred);
    apply(it, power);
    it->duration = it->active = duration();
    it->power = power;
    return power;
}

void BlessSpell::apply(Item it, int power) const
{
    for (int n = 0; n < MAXATTRIB; n++) {
        it->attrib[n][IB_ACTIVE] = power / 5 + 3;
    }
}

int MagicShieldSpell::fill(Item it, Character c, int power) const
{
    it->duration = it->active = spell_race_mod(power * 256, c->kindred);
    apply(it, power);
    it->power = it->active / 256;
    return power;
}

int HealSpell::cast(Character c, Character target, int power) const
{
    return tell_good(c, target, power, [&](Character who) {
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

const LightSpell light{};
const ProtectSpell protect{};
const EnhanceSpell enhance{};
const BlessSpell bless{};
const MagicShieldSpell magic_shield{};
const HealSpell heal{};

} // namespace

const Ability &light_spell = light;
const Ability &protect_spell = protect;
const Ability &enhance_spell = enhance;
const Ability &bless_spell = bless;
const Ability &magic_shield_spell = magic_shield;
const Ability &heal_spell = heal;
