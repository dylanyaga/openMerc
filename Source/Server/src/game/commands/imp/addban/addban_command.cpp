/*
 * AddbanCommand (game/commands/imp/addban/addban_command.h).
 */
#include "core/server.h"
#include "game/commands/imp/addban/addban_command.h"
#include "game/do.h"
#include "game/god/god.h"

void AddbanCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_add_ban(Character(cn), Character(dbatoi(arg[1])));
}

const char *AddbanCommand::args() const
{
    return "<player>";
}

const char *AddbanCommand::summary() const
{
    return "ban a player's networks";
}

const char *AddbanCommand::detail() const
{
    return "Bans every network (the first three numbers of an address) the player logged in from. #listban shows the "
           "list.";
}
