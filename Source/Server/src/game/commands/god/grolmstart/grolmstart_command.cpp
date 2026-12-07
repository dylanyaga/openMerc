/*
 * GrolmstartCommand (game/commands/god/grolmstart/grolmstart_command.h).
 */
#include "core/server.h"
#include "game/commands/god/grolmstart/grolmstart_command.h"
#include "game/god/god.h"

void GrolmstartCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    god_grolm_start(Character(cn));
}

const char *GrolmstartCommand::summary() const
{
    return "send Grolmy on a run";
}

const char *GrolmstartCommand::detail() const
{
    return "Sends Grolmy the runner out, if it is at home.";
}
