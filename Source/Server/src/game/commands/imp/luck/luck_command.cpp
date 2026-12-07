/*
 * LuckCommand (game/commands/imp/luck/luck_command.h).
 */
#include "core/server.h"
#include "game/commands/imp/luck/luck_command.h"
#include "game/god/god.h"

void LuckCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_luck(Character(cn), Character(Character(cn).char_from_arg(arg[1])), atoi(arg[2]));
}

const char *LuckCommand::args() const
{
    return "<player> <value>";
}

const char *LuckCommand::summary() const
{
    return "set a player's luck";
}

const char *LuckCommand::detail() const
{
    return "Sets the player's luck (#info shows it). #noluck sets it negative.";
}
