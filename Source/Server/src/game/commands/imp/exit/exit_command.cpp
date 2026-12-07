/*
 * ExitCommand (game/commands/imp/exit/exit_command.h).
 */
#include "core/server.h"
#include "game/commands/imp/exit/exit_command.h"
#include "game/god/god.h"

void ExitCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    god_exit_usurp(Character(cn));
}

const char *ExitCommand::summary() const
{
    return "end #usurp";
}

const char *ExitCommand::detail() const
{
    return "Back to your own body, at the temple; the rights the NPC had are dropped.";
}
