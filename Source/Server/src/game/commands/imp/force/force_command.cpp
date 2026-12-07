/*
 * ForceCommand (game/commands/imp/force/force_command.h).
 */
#include "core/server.h"
#include "game/commands/imp/force/force_command.h"
#include "game/god/god.h"

void ForceCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    auto &arg = a.arg;
    auto &args = a.args;
    god_force(Character(cn), arg[1], args[1]);
}

const char *ForceCommand::args() const
{
    return "<char> <text>";
}

const char *ForceCommand::summary() const
{
    return "make a char say something";
}

const char *ForceCommand::detail() const
{
    return "The character says the text as if they had typed it. Only gods may force players.";
}
