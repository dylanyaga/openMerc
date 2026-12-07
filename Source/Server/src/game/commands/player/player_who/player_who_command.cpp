/*
 * PlayerWhoCommand (game/commands/player/player_who/player_who_command.h).
 */
#include "core/server.h"
#include "game/commands/player/player_who/player_who_command.h"
#include "game/god/god.h"

void PlayerWhoCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    user_who(Character(cn));
}

const char *PlayerWhoCommand::summary() const
{
    return "players online";
}

const char *PlayerWhoCommand::detail() const
{
    return "Lists the players online with rank and area.";
}
