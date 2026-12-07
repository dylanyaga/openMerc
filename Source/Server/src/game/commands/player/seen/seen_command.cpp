/*
 * SeenCommand (game/commands/player/seen/seen_command.h).
 */
#include "core/server.h"
#include "game/commands/player/seen/seen_command.h"

void SeenCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    auto &arg = a.arg;
    Character(cn).tell_last_seen(arg[1]);
}

const char *SeenCommand::args() const
{
    return "<player>";
}

const char *SeenCommand::summary() const
{
    return "when a player was last on";
}

const char *SeenCommand::detail() const
{
    return "Tells you when that player last logged in or out.";
}
