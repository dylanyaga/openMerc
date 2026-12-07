/*
 * NoluckCommand (game/commands/imp/noluck/noluck_command.h).
 */
#include "core/server.h"
#include "game/commands/imp/noluck/noluck_command.h"
#include "game/god/god.h"

void NoluckCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_luck(Character(cn), Character(Character(cn).char_from_arg(arg[1])), -atoi(arg[2]));
}

const char *NoluckCommand::args() const
{
    return "<player> <value>";
}

const char *NoluckCommand::summary() const
{
    return "set luck to -value";
}

const char *NoluckCommand::detail() const
{
    return "Sets the player's luck to minus the value.";
}
