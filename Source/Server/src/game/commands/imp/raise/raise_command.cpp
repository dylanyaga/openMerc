/*
 * RaiseCommand (game/commands/imp/raise/raise_command.h).
 */
#include "core/server.h"
#include "game/commands/imp/raise/raise_command.h"
#include "game/god/god.h"

void RaiseCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    auto &arg = a.arg;
    ExpRaise().apply(Character(cn), Character(Character(cn).char_from_arg(arg[1])), atoi(arg[2]));
}

const char *RaiseCommand::args() const
{
    return "<char> <exp>";
}

const char *RaiseCommand::summary() const
{
    return "give experience";
}

const char *RaiseCommand::detail() const
{
    return "Gives the character that much experience; the player is told.";
}
