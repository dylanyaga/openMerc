/*
 * LookdepotCommand (game/commands/greater_god/lookdepot/lookdepot_command.h).
 */
#include "core/server.h"
#include "game/commands/greater_god/lookdepot/lookdepot_command.h"
#include "game/god/god.h"

void LookdepotCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    auto &arg = a.arg;
    DepotLook().show(Character(cn), arg[1]);
}

const char *LookdepotCommand::args() const
{
    return "<player>";
}

const char *LookdepotCommand::summary() const
{
    return "a player's depot";
}

const char *LookdepotCommand::detail() const
{
    return "The items in the player's depot, with their numbers (for #steal).";
}
