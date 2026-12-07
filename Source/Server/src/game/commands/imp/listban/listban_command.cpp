/*
 * ListbanCommand (game/commands/imp/listban/listban_command.h).
 */
#include "core/server.h"
#include "game/commands/imp/listban/listban_command.h"
#include "game/god/god.h"

void ListbanCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    god_list_ban(Character(cn));
}

const char *ListbanCommand::summary() const
{
    return "show the ban list";
}

const char *ListbanCommand::detail() const
{
    return "The banned networks, by number.";
}
