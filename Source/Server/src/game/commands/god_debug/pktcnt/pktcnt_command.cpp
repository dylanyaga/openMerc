/*
 * PktcntCommand (game/commands/god_debug/pktcnt/pktcnt_command.h).
 */
#include "core/server.h"
#include "game/commands/god_debug/pktcnt/pktcnt_command.h"

void PktcntCommand::run(Character c, CommandArgs &a) const
{
    game().packet_stats.log();
}

const char *PktcntCommand::summary() const
{
    return "packet counts to the log";
}

const char *PktcntCommand::detail() const
{
    return "Writes the bytes sent per packet type to the server log.";
}
