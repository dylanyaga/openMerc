/*
 * ShoutCommand (game/commands/player/shout/shout_command.h).
 */
#include "core/server.h"
#include "game/commands/player/shout/shout_command.h"

void ShoutCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    auto &args = a.args;
    Character(cn).shout(args[0]);
}

const char *ShoutCommand::args() const
{
    return "<text>";
}

const char *ShoutCommand::summary() const
{
    return "talk to all players";
}

const char *ShoutCommand::detail() const
{
    return "Every player hears it, unless they turned shouts off or ignore you. Costs 50 endurance.";
}
