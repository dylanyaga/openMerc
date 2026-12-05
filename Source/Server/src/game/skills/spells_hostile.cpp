/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

 **************************************************************************/

/*
 * The spells against an enemy: Curse and Stun, rows of one HostileSpell
 * (HostileRow); skill_driver.cpp's table points to them (abilities.h).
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

/* a spell against an enemy (curse, stun): what tells one from another */
struct HostileRow {
    int sk;                /* the skill, and the spell item's temp */
    const char *item_name; /* the spell item's name */
    const char *where;     /* named in the log when no item could be made */
    int sprite;            /* the spell item's sprite[1] */
    int cost;              /* mana */
    int d20;               /* the focus roll's d20 against the target's Resist */
    int exhaust;           /* ticks of exhaustion after it */
    /* the order quirks kept: Curse pays its mana before the may-attack check
       (a refused curse costs mana), Stun after; Stun tells and angers the
       target before adding the spell (so even when it doesn't take), Curse
       only once it took */
    bool pay_before_may_attack;
    bool tell_before_adding;
    bool seen_by_reference; /* seen names the target by reference, not name */
    /* sets what the spell takes (stat, duration) on the item from its power */
    void (*fill)(Item it, int power);
    const char *not_self;    /* "You cannot curse yourself!" */
    const char *failed_seen; /* to a target who senses a failed cast ("%s": the caster) */
    const char *cast_on_you; /* to a target who senses the caster */
    const char *felt;        /* to a target who doesn't */
    const char *seen;        /* to the caster ("%s": the target) */
    const char *chlog_on;    /* the caster's chlog line */
};

/* a spell against an enemy: the chosen target, else whom the caster
   attacks; also cast on those next to the caster who attack it */
class HostileSpell final : public Spell {
  public:
    constexpr explicit HostileSpell(const HostileRow &row) : row_(row)
    {}
    void use(Character c) const override;
    int cast(Character c, Character target, int power) const override;

  private:
    const HostileRow &row_;
};

} // namespace

int HostileSpell::cast(Character c, Character target, int power) const
{
    if (target.has(CF_IMMORTAL)) {
        return 0;
    }

    Item spell_item = Item::create_or_log(IT_BLANK, row_.where);
    if (!spell_item) {
        return 0;
    }

    power = spell_immunity(power, target->skill[SK_IMMUN][ST_TOTAL]);

    power = spell_race_mod(power, c->kindred);
    copy_text(spell_item->name, row_.item_name);
    spell_item->flags |= IF_SPELL;
    spell_item->sprite[1] = row_.sprite;
    spell_item->temp = row_.sk;
    spell_item->power = power;
    row_.fill(spell_item, power);

    auto give = [&]() {
        if (!target.add_spell(spell_item)) {
            c.log(1, "Magical interference neutralised the %s's effect.\n", spell_item->name);
            return false;
        }
        return true;
    };

    if (!row_.tell_before_adding && !give()) {
        return 0;
    }
    if (target->skill[SK_SENSE][ST_TOTAL] + 10 > power) {
        target.log(1, row_.cast_on_you, c->reference);
    } else {
        target.log(0, "%s", row_.felt);
    }
    c.log(1, row_.seen, row_.seen_by_reference ? target->reference : target->name);
    if (!target.is_ignoring_spells()) {
        target.notice_got_hit(c, 0);
    }
    c.notice_did_hit(target, 0);
    target.hear_sound(c.sound_of(SND_HOSTILE_SPELL));
    c.hear_sound(c.sound_of(SND_CAST));
    chlog(c.nr(), row_.chlog_on, target->name);
    if (row_.tell_before_adding && !give()) {
        return 0;
    }

    target.show_effect(FX_EVILMAGIC);

    return 1;
}

void HostileSpell::use(Character c) const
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
        c.log(0, "%s", row_.not_self);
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

    if (row_.pay_before_may_attack && spellcost(c, row_.cost)) {
        return;
    }

    if (!c.may_attack(target, 1)) {
        chlog(c.nr(), "Prevented from attacking %s (%d)", target->name, target.nr());
        return;
    }

    if (!row_.pay_before_may_attack && spellcost(c, row_.cost)) {
        return;
    }

    int skill = c->skill[row_.sk][ST_TOTAL];
    if (c.chance_base(skill, row_.d20, target->skill[SK_RESIST][ST_TOTAL])) {
        if (c != target && target->skill[SK_SENSE][ST_TOTAL] > skill + 5) {
            target.log(0, row_.failed_seen, c->reference);
            if (!target.is_ignoring_spells()) {
                target.notice_got_miss(c);
            }
        }
        return;
    }

    if (target.has(CF_IMMORTAL)) {
        c.log(0, "You lost your focus.\n");
        return;
    }

    cast(c, target, skill);

    /* and those next to the caster who attack it */
    for (int off : {1, -1, MAPX, -MAPX}) {
        Character co = Tile(c.pos() + off).character();
        if (co && co->attack_cn == c.nr() && target != co) {
            if (skill + RANDOM(20) > co->skill[SK_RESIST][ST_TOTAL] + RANDOM(20)) {
                cast(c, co, skill);
            }
        }
    }

    c.show_effect(FX_CASTERMAGIC);

    add_exhaust(c, row_.exhaust);
}

namespace {

void fill_curse(Item it, int power)
{
    for (int n = 0; n < MAXATTRIB; n++) {
        it->attrib[n][IB_ACTIVE] = -(power / 3); //(power/3+10);
    }
    it->duration = it->active = minutes(2);
}

void fill_stun(Item it, int power)
{
    it->duration = it->active = power + TICKS;
}

constexpr HostileRow curse_row{SK_CURSE,
                               "Curse",
                               "spell_curse",
                               89,
                               35,
                               10,
                               seconds(4),
                               true,
                               false,
                               false,
                               fill_curse,
                               "You cannot curse yourself!\n",
                               "%s tried to cast curse on you but failed.\n",
                               "%s cast curse on you.\n",
                               "You have been cursed.\n",
                               "%s was cursed.\n",
                               "Cast Curse on %s"};
constexpr HostileRow stun_row{SK_STUN,
                              "Stun",
                              "skill_stun",
                              91,
                              20,
                              12,
                              seconds(3),
                              false,
                              true,
                              true,
                              fill_stun,
                              "You cannot stun yourself!\n",
                              "%s tried to cast stun on you but failed.\n",
                              "%s cast stun on you.\n",
                              "You have been stunned.\n",
                              "%s was stunned.\n",
                              "Cast Stun on %s"};

} // namespace

namespace {

const HostileSpell curse{curse_row};
const HostileSpell stun{stun_row};

} // namespace

const Ability &curse_spell = curse;
const Ability &stun_spell = stun;
