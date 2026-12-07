/*
 * GodPasswordCommand (game/commands/god/god_password/god_password_command.h).
 */
#include "core/server.h"
#include "game/commands/god/god_password/god_password_command.h"
#include "game/do.h"
#include "game/god/god.h"

void GodPasswordCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_change_pass(Character(cn), Character(dbatoi(arg[1])), arg[2]);
}

const char *GodPasswordCommand::args() const
{
    return "<player> [<pw>]";
}

const char *GodPasswordCommand::summary() const
{
    return "a player's password";
}

const char *GodPasswordCommand::detail() const
{
    return "Sets the player's login password; without one it is removed.";
}
