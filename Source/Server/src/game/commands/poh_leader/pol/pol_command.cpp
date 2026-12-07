/*
 * PolCommand (game/commands/poh_leader/pol/pol_command.h).
 */
#include "core/server.h"
#include "game/commands/poh_leader/pol/pol_command.h"
#include "game/do.h"
#include "game/god/god.h"

void PolCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_set_flag(Character(cn), Character(dbatoi(arg[1])), CF_POH_LEADER);
}

const char *PolCommand::args() const
{
    return "<player>";
}

const char *PolCommand::summary() const
{
    return "add/remove a POH leader";
}

const char *PolCommand::detail() const
{
    return "Makes the player a leader of the Purple of Honour, or no longer one.";
}
