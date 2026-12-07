/*
 * PlayerPasswordCommand (game/commands/player/player_password/player_password_command.h).
 */
#include "core/server.h"
#include "game/commands/player/player_password/player_password_command.h"
#include "game/god/god.h"

void PlayerPasswordCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_change_pass(Character(cn), Character(cn), arg[1]);
}

const char *PlayerPasswordCommand::args() const
{
    return "[<password>]";
}

const char *PlayerPasswordCommand::summary() const
{
    return "set your password";
}

const char *PlayerPasswordCommand::detail() const
{
    return "Sets the password this character asks for at login (up to 15 characters). #password alone removes it.";
}
