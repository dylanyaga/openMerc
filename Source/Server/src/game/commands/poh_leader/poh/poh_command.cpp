/*
 * PohCommand (game/commands/poh_leader/poh/poh_command.h).
 */
#include "core/server.h"
#include "game/commands/poh_leader/poh/poh_command.h"
#include "game/do.h"
#include "game/god/god.h"

void PohCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_set_flag(Character(cn), Character(dbatoi(arg[1])), CF_POH);
}

const char *PohCommand::args() const
{
    return "<player>";
}

const char *PohCommand::summary() const
{
    return "add/remove a POH member";
}

const char *PohCommand::detail() const
{
    return "Makes the player a member of the Purple of Honour, or no longer one.";
}
