/*
 * EffectCommand (game/commands/god_debug/effect/effect_command.h).
 */
#include "core/server.h"
#include "game/commands/god_debug/effect/effect_command.h"

void EffectCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    Character(cn).effectlist();
}

const char *EffectCommand::summary() const
{
    return "list the active effects";
}

const char *EffectCommand::detail() const
{
    return "Every effect in the game, by number.";
}
