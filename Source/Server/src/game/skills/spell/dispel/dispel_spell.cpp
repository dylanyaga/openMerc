/*
 * DispelSpell (game/skills/spell/dispel/dispel_spell.h).
 */
#include "core/server.h"
#include "game/skills/spell/dispel/dispel_spell.h"
#include "game/effects/effect_kind.h"
#include "core/helper.h"
#include "core/raise_cost.h"
#include "game/items/item_data.h"
#include "app/game_log.h"
#include "game/skills/spell_steps.h"
#include "game/skills/abilities.h"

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

    if (spellcost(c, cost())) {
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
                other.notice_got_hit(c, 0);
            }
            c.notice_did_hit(other, 0);
        }
        other.hear_sound(c.sound_of(SND_CAST));
        c.hear_sound(c.sound_of(SND_CAST));
        chlog(c.nr(), "Cast Dispel on %s", other->name);
        other.show_effect(FX_GOODMAGIC);
    } else {
        Item gone((int)c->spell[nr]);
        gone->used = USE_EMPTY;
        c->spell[nr] = 0;
        c.update();

        c.log(1, "%s has been removed.\n", gone->name);
        c.hear_sound(c.sound_of(SND_CAST));
        chlog(c.nr(), "Cast Dispel");
        c.show_effect(FX_GOODMAGIC);
    }

    add_exhaust(c, seconds(2));

    c.show_effect(FX_CASTERMAGIC);

    //      Character(cn)->errno=ERR_SUCCESS;
}

namespace {

const DispelSpell dispel{};

} // namespace

const Ability &dispel_spell = dispel;
