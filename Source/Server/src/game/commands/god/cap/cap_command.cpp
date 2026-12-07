/*
 * CapCommand (game/commands/god/cap/cap_command.h).
 */
#include "core/server.h"
#include "game/commands/god/cap/cap_command.h"

void CapCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    auto &arg = a.arg;
    game().login.set_limit(Character(cn), atoi(arg[1]));
}

const char *CapCommand::args() const
{
    return "<players>";
}

const char *CapCommand::summary() const
{
    return "limit the players online";
}

const char *CapCommand::detail() const
{
    return "From that many players on, the rest wait in a queue (staff and the golden list first; gods always get "
           "in). #cap 0 turns it off.";
}
