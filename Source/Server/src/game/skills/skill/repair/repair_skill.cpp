/*
 * RepairSkill (game/skills/skill/repair/repair_skill.h).
 */
#include "core/server.h"
#include "game/skills/skill/repair/repair_skill.h"
#include "game/effects/effect_kind.h"
#include "core/helper.h"
#include "app/game_log.h"
#include "game/skills/spell_steps.h"
#include "game/skills/abilities.h"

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

namespace {

const RepairSkill repair{};

} // namespace

const Ability &repair_skill = repair;
