/*
 * ImpImmortalCommand (game/commands/imp/imp_immortal/imp_immortal_command.h).
 */
#include "core/server.h"
#include "game/commands/imp/imp_immortal/imp_immortal_command.h"
#include "game/god/god.h"

void ImpImmortalCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    god_set_flag(Character(cn), Character(cn), CF_IMMORTAL);
}

const char *ImpImmortalCommand::summary() const
{
    return "toggle immortal (usurping)";
}

const char *ImpImmortalCommand::detail() const
{
    return "While usurping: makes the NPC you play immortal, or mortal again.";
}
