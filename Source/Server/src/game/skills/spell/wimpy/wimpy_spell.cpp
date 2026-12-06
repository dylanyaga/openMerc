/*
 * WimpySpell (game/skills/spell/wimpy/wimpy_spell.h).
 */
#include "core/server.h"
#include "game/skills/spell/wimpy/wimpy_spell.h"
#include "game/effects/effect_kind.h"
#include "core/helper.h"
#include "core/raise_cost.h"
#include "game/items/item_data.h"
#include "app/game_log.h"
#include "game/skills/spell_steps.h"
#include "game/skills/abilities.h"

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

    if (pay_endurance(c, 20, "You're too exhausted to call on your Guardian Angel.\n")) {
        return;
    }

    Item angel = Item::create_or_log(IT_BLANK, "skill_wimp");
    if (!angel) {
        return;
    }

    copy_text(angel->name, "Guardian Angel");
    angel->flags |= IF_SPELL | IF_PERMSPELL;
    angel->hp[IB_WORN] = -1;
    angel->end[IB_WORN] = -1;
    angel->mana[IB_WORN] = -1;
    angel->sprite[1] = 94;
    angel->duration = angel->active = hours(2);
    angel->temp = SK_WIMPY;
    angel->power = c->skill[SK_WIMPY][ST_TOTAL];

    if (!c.add_spell(angel)) {
        c.log(1, "Magical interference neutralised the %s's effect.\n", angel->name);
        return;
    }
    c.log(1, "Guardian Angel active!\n");
    c.hear_sound(c.sound_of(SND_CAST));
    chlog(c.nr(), "Cast Wimp");

    c.show_effect(FX_CASTERMAGIC);
    c.show_effect(FX_GOODMAGIC);

    //      Character(cn)->errno=ERR_SUCCESS;
}

namespace {

const WimpySpell wimpy{};

} // namespace

const Ability &wimpy_spell = wimpy;
