/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

 **************************************************************************/

/*
 * The skills that aren't magic: Repair and Warcry, and what using a
 * passive skill does (tells its note); skill_driver.cpp's table points to
 * them (abilities.h).
 */

#include "core/server.h"
#include "game/effects/effect_kind.h"
#include "core/helper.h"
#include "app/game_log.h"
#include "game/skills/spell_steps.h"
#include "game/skills/abilities.h"

namespace {

class RepairSkill final : public Skill {
  public:
    void use(Character c) const override;
};

class WarcrySkill final : public Skill {
  public:
    void use(Character c) const override;

  private:
    /* the warcry on target: 1 = it was frightened */
    int frighten(Character c, Character target, int power) const;
};

} // namespace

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
    if (pay_endurance(c, it->power, "You're too exhausted to repair that.\n")) {
        return;
    }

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
        target.notice_got_hit(c, 0);
    }

    Item stun = Item::create_or_log(IT_BLANK, "skill_warcry");
    if (!stun) {
        return 0;
    }

    copy_text(stun->name, "War-Stun");
    stun->flags |= IF_SPELL;
    stun->sprite[1] = 91;
    stun->duration = stun->active = seconds(3);
    stun->temp = SK_WARCRY2;
    stun->power = power;

    target.add_spell(stun);

    Item cry = Item::create_or_log(IT_BLANK, "skill_warcry");
    if (!cry) {
        return 0;
    }

    copy_text(cry->name, "Warcry");
    cry->flags |= IF_SPELL;
    for (n = 0; n < MAXATTRIB; n++) {
        cry->attrib[n][IB_ACTIVE] = -15;
    }
    cry->sprite[1] = 89;
    cry->duration = cry->active = minutes(1);
    cry->temp = SK_WARCRY;
    cry->power = power / 2;

    target.add_spell(cry);

    chlog(c.nr(), "Cast Warcry on %s", target->name);

    target.show_effect(FX_EVILMAGIC);

    return 1;
}

void WarcrySkill::use(Character c) const
{
    int power, xf, yf, xt, yt, x, y, hit = 0, miss = 0;

    if (pay_endurance(c, 150, "You're too exhausted!\n")) {
        return;
    }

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

void PassiveSkill::use(Character c) const
{
    c.log(0, "%s", note());
}

namespace {

/* the passive skills, by when they work */
class LockSkill final : public PassiveSkill {
  public:
    const char *note() const override
    {
        return "You cannot use this skill directly. Hold a lock-pick under your mouse cursor and click on the door.\n";
    }
};

class ImmunitySkill final : public PassiveSkill {
  public:
    const char *note() const override
    {
        return "You use this skill automatically when someone casts evil spells on you.\n";
    }
};

/* Regenerate, Rest, Meditate */
class StillSkill final : public PassiveSkill {
  public:
    const char *note() const override
    {
        return "You use this skill automatically when you stand still.\n";
    }
};

/* the weapon skills and Surround Hit */
class FightingSkill final : public PassiveSkill {
  public:
    const char *note() const override
    {
        return "You use this skill automatically when you fight.\n";
    }
};

/* Concentrate */
class CastingSkill final : public PassiveSkill {
  public:
    const char *note() const override
    {
        return "You use this skill automatically when you cast spells.\n";
    }
};

const RepairSkill repair{};
const WarcrySkill warcry{};
const LockSkill lock{};
const ImmunitySkill immunity{};
const StillSkill still{};
const FightingSkill fighting{};
const CastingSkill casting{};

} // namespace

const Ability &repair_skill = repair;
const Ability &warcry_skill = warcry;
const Ability &lock_skill = lock;
const Ability &immunity_skill = immunity;
const Ability &still_skill = still;
const Ability &fighting_skill = fighting;
const Ability &casting_skill = casting;
