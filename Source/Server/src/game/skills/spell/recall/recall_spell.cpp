/*
 * RecallSpell (game/skills/spell/recall/recall_spell.h).
 */
#include "core/server.h"
#include "game/skills/spell/recall/recall_spell.h"
#include "game/effects/effect_kind.h"
#include "core/helper.h"
#include "core/raise_cost.h"
#include "game/items/item_data.h"
#include "app/game_log.h"
#include "game/skills/spell_steps.h"
#include "game/skills/abilities.h"

void RecallSpell::use(Character c) const
{
    if (is_exhausted(c)) {
        return;
    }

    if (spellcost(c, cost())) {
        return;
    }
    if (chance(c, 18)) {
        return;
    }

    Item spell_item = Item::create_or_log(IT_BLANK, "skill_recall");
    if (!spell_item) {
        return;
    }

    copy_text(spell_item->name, "Recall");
    spell_item->flags |= IF_SPELL;
    spell_item->sprite[1] = 90;
    spell_item->duration = spell_item->active = max(TICKS / 2, 60 - (c->skill[SK_RECALL][ST_TOTAL] / 4));
    spell_item->temp = SK_RECALL;
    spell_item->power = c->skill[SK_RECALL][ST_TOTAL];
    RecallData(spell_item).set_x(c->temple_x);
    RecallData(spell_item).set_y(c->temple_y);

    if (!c.add_spell(spell_item)) {
        c.log(1, "Magical interference neutralised the %s's effect.\n", spell_item->name);
        return;
    }
    chlog(c.nr(), "Cast Recall");

    add_exhaust(c, TICKS);

    c.show_effect(FX_CASTERMAGIC);

    //      Character(cn)->errno=ERR_SUCCESS;
}

namespace {

const RecallSpell recall{};

} // namespace

const Ability &recall_spell = recall;
