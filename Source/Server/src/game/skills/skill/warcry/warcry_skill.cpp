/*
 * WarcrySkill (game/skills/skill/warcry/warcry_skill.h).
 */
#include "core/server.h"
#include "game/skills/skill/warcry/warcry_skill.h"
#include "game/effects/effect_kind.h"
#include "core/helper.h"
#include "app/game_log.h"
#include "game/skills/spell_steps.h"
#include "game/skills/abilities.h"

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
    c.log(1, "You cry out loud and clear. You affected %d of %d creatures in range.\n", hit, hit + miss);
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

    copy_text(stun->name, "Warcry Stun");
    stun->flags |= IF_SPELL;
    stun->sprite[1] = 91;
    stun->duration = stun->active = seconds(3);
    stun->temp = SK_WARCRY_STUN;
    stun->power = power;

    target.add_spell(stun);

    Item fear = Item::create_or_log(IT_BLANK, "skill_warcry");
    if (!fear) {
        return 0;
    }

    copy_text(fear->name, "Warcry Fear");
    fear->flags |= IF_SPELL;
    for (n = 0; n < MAXATTRIB; n++) {
        fear->attrib[n][IB_ACTIVE] = -15;
    }
    fear->sprite[1] = 89;
    fear->duration = fear->active = minutes(1);
    fear->temp = SK_WARCRY_FEAR;
    fear->power = power / 2;

    target.add_spell(fear);

    chlog(c.nr(), "Cast Warcry on %s", target->name);

    target.show_effect(FX_EVILMAGIC);

    return 1;
}

namespace {

const WarcrySkill warcry{};

} // namespace

const Ability &warcry_skill = warcry;
