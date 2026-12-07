/*
 * DelbanCommand (game/commands/imp/delban/delban_command.h).
 */
#include "core/server.h"
#include "game/commands/imp/delban/delban_command.h"
#include "game/god/god.h"

void DelbanCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_del_ban(Character(cn), atoi(arg[1]));
}

const char *DelbanCommand::args() const
{
    return "<number>";
}

const char *DelbanCommand::summary() const
{
    return "remove a ban";
}

const char *DelbanCommand::detail() const
{
    return "Removes that entry (#listban shows the numbers) from the ban list.";
}
