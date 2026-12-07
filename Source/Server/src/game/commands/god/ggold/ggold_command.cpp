/*
 * GgoldCommand (game/commands/god/ggold/ggold_command.h).
 */
#include "core/server.h"
#include "game/commands/god/ggold/ggold_command.h"
#include "game/god/god.h"

void GgoldCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_gold_char(Character(cn), Character(Character(cn).char_from_arg(arg[1])), atoi(arg[2]), arg[3]);
}

const char *GgoldCommand::args() const
{
    return "<char> <gold> [<silver>]";
}

const char *GgoldCommand::summary() const
{
    return "give money";
}

const char *GgoldCommand::detail() const
{
    return "Adds the money to the character's purse; they are told.";
}
