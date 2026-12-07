/*
 * KickCommand (game/commands/imp/kick/kick_command.h).
 */
#include "core/server.h"
#include "game/commands/imp/kick/kick_command.h"
#include "game/do.h"
#include "game/god/god.h"

void KickCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_kick(Character(cn), Character(dbatoi(arg[1])));
}

const char *KickCommand::args() const
{
    return "<player>";
}

const char *KickCommand::summary() const
{
    return "throw a player out";
}

const char *KickCommand::detail() const
{
    return "Logs the player out at once; they cannot log in again until the next Astonian day (about 80 minutes).";
}
