/*
 * PktclCommand (game/commands/god_debug/pktcl/pktcl_command.h).
 */
#include "core/server.h"
#include "game/commands/god_debug/pktcl/pktcl_command.h"

void PktclCommand::run(Character c, CommandArgs &a) const
{
    game().command_stats.log();
}

const char *PktclCommand::summary() const
{
    return "client commands to the log";
}

const char *PktclCommand::detail() const
{
    return "Writes how often each client command came in to the server log.";
}
