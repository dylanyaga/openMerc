/*
 * IinfoCommand (game/commands/god/iinfo/iinfo_command.h).
 */
#include "core/server.h"
#include "game/commands/god/iinfo/iinfo_command.h"
#include "game/god/god.h"

void IinfoCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_iinfo(Character(cn), atoi(arg[1]));
}

const char *IinfoCommand::args() const
{
    return "<item number>";
}

const char *IinfoCommand::summary() const
{
    return "describe an item";
}

const char *IinfoCommand::detail() const
{
    return "The item, its owner and its position.";
}
