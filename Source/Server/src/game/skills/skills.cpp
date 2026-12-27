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
 * The skills that aren't magic (game/skills/skill.h): repair, warcry and the
 * ones that work by themselves.
 */
#include "Common/spell_visuals.h"
#include "core/server.h"
#include "Common/pictures.h"
#include "game/skills/abilities.h"
#include "game/skills/skill.h"
#include "game/effects/effect_kind.h"
#include "core/helper.h"
#include "app/game_log.h"
#include "game/skills/spell_steps.h"

void PassiveSkill::use(Character c) const
{
    c.log(0, "%s", note_);
}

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

    Item it = c.hand().item();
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
        c.hand().hold(fresh);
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

void WarcrySkill::use(Character c) const
{
    int power, xf, yf, xt, yt, x, y, hit = 0, miss = 0;

    if (pay_endurance(c, 150, "You're too exhausted!\n")) {
        return;
    }

    power = c->skill[SK_WARCRY][ST_TOTAL];

    // 10 tiles in every direction (inside the map's outer row and column)
    xf = max(1, c->x - 10);
    yf = max(1, c->y - 10);
    xt = min(MAPX - 2, c->x + 10);
    yt = min(MAPY - 2, c->y + 10);

    for (x = xf; x <= xt; x++) {
        for (y = yf; y <= yt; y++) {
            if (Character co = Tile::at(x, y).character(); co && co != c) { // not the warcrier himself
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
    c.show_spell_visual(SPELL_VISUAL_WARCRY);
    c.log(1, "You cry out loud and clear. You affected %d of %d creatures in range.\n", hit, hit + miss);
}

int WarcrySkill::frighten(Character c, Character target, int power) const
{
    int n;

    // dont affect shopkeepers and quest givers unless they're a direct target
    if (c->attack_cn != target.nr() && target.has(CF_INNOCENT)) {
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
    for (n = 0; n < GROUP_MEMBERS; n++) {
        if (c->player.group_members[n] == target.nr()) {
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

    copy_text(stun->name, "Warcry Stun");
    stun->flags |= IF_SPELL;
    stun->sprite[1] = (unsigned short)game().sprites.number(Picture::stun);
    stun->duration = stun->active = seconds(3);
    stun->temp = SK_WARCRY_STUN;
    stun->power = power;

    target.add_effect(stun);

    Item fear = Item::create_or_log(IT_BLANK, "skill_warcry");
    if (!fear) {
        return 0;
    }

    copy_text(fear->name, "Warcry Fear");
    fear->flags |= IF_SPELL;
    for (n = 0; n < MAXATTRIB; n++) {
        fear->attrib[n][IB_ACTIVE] = -15;
    }
    fear->sprite[1] = (unsigned short)game().sprites.number(Picture::curse);
    fear->duration = fear->active = minutes(1);
    fear->temp = SK_WARCRY_FEAR;
    fear->power = power / 2;

    target.add_effect(fear);

    chlog(c.nr(), "Cast Warcry on %s", target->name);

    target.show_spell_visual(SPELL_VISUAL_WARCRY_HIT);

    return 1;
}

namespace {

const RepairSkill repair{};
const WarcrySkill warcry{};

/* the passive skills, by when they work */
const PassiveSkill lock{
        "You cannot use this skill directly. Hold a lock-pick under your mouse cursor and click on the door.\n"};
const PassiveSkill immunity{"You use this skill automatically when someone casts evil spells on you.\n"};
/* Regenerate, Rest, Meditate */
const PassiveSkill still{"You use this skill automatically when you stand still.\n"};
/* the weapon skills and Surround Hit */
const PassiveSkill fighting{"You use this skill automatically when you fight.\n"};
/* Concentrate */
const PassiveSkill casting{"You use this skill automatically when you cast spells.\n"};

} // namespace

const Ability &repair_skill = repair;
const Ability &warcry_skill = warcry;
const Ability &lock_skill = lock;
const Ability &immunity_skill = immunity;
const Ability &still_skill = still;
const Ability &fighting_skill = fighting;
const Ability &casting_skill = casting;
