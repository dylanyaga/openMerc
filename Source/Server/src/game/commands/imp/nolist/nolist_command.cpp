/*
 * NolistCommand (game/commands/imp/nolist/nolist_command.h).
 */
#include "core/server.h"
#include "game/commands/imp/nolist/nolist_command.h"
#include "game/do.h"
#include "game/god/god.h"

void NolistCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_set_flag(Character(cn), Character(dbatoi(arg[1])), CF_NOLIST);
}

const char *NolistCommand::args() const
{
    return "<player>";
}

const char *NolistCommand::summary() const
{
    return "hide from the web lists";
}

const char *NolistCommand::detail() const
{
    return "Hides the player from the web site's player lists, or shows them again.";
}
