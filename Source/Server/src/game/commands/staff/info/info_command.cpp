/*
 * InfoCommand (game/commands/staff/info/info_command.h).
 */
#include "core/server.h"
#include "game/commands/staff/info/info_command.h"
#include "game/god/god.h"

void InfoCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_info(Character(cn), Character(Character(cn).char_from_arg(arg[1])));
}

const char *InfoCommand::args() const
{
    return "[<char>]";
}

const char *InfoCommand::summary() const
{
    return "a character's stats";
}

const char *InfoCommand::detail() const
{
    return "Rank, hit points, endurance, mana, speed and money; imps and gods see more (kills, luck, online time). "
           "Staff can look up players only, and nobody but gods can look up a god.";
}
