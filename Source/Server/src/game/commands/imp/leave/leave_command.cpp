/*
 * LeaveCommand (game/commands/imp/leave/leave_command.h).
 */
#include "core/server.h"
#include "game/commands/imp/leave/leave_command.h"

namespace {

void do_leave(Character cn)
{
    game().announcer.announce(cn, Character(), "%s left the game.\n", cn->name);
    cn->flags |= (CF_NOWHO | CF_INVISIBLE);
}

} // namespace

void LeaveCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    do_leave(Character(cn));
}

const char *LeaveCommand::summary() const
{
    return "fake leaving the game";
}

const char *LeaveCommand::detail() const
{
    return "Makes you invisible and hidden from #who, and everyone is told you left.";
}
