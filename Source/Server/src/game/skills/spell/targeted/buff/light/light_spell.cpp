/*
 * LightSpell (game/skills/spell/targeted/buff/light/light_spell.h).
 */
#include "core/server.h"
#include "game/skills/spell/targeted/buff/light/light_spell.h"
#include "game/effects/effect_kind.h"
#include "core/helper.h"
#include "app/game_log.h"
#include "game/skills/spell_steps.h"
#include "game/skills/abilities.h"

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

namespace {

const LightSpell light{};

} // namespace

const Ability &light_spell = light;
