/*
 * TinfoCommand (game/commands/god/tinfo/tinfo_command.h).
 */
#include "core/server.h"
#include "game/commands/god/tinfo/tinfo_command.h"
#include "game/god/god.h"

void TinfoCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_tinfo(Character(cn), atoi(arg[1]));
}

const char *TinfoCommand::args() const
{
    return "<template>";
}

const char *TinfoCommand::summary() const
{
    return "find an item of a template";
}

const char *TinfoCommand::detail() const
{
    return "The first item of that template in the game, with its owner and position.";
}
