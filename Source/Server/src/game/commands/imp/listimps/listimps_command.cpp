/*
 * ListimpsCommand (game/commands/imp/listimps/listimps_command.h).
 */
#include "core/server.h"
#include "game/commands/imp/listimps/listimps_command.h"
#include "game/god/god.h"

void ListimpsCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    god_implist(Character(cn));
}

const char *ListimpsCommand::summary() const
{
    return "show all imps";
}

const char *ListimpsCommand::detail() const
{
    return "Every imp, online or not.";
}
