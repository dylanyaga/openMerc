/*
 * StopCommand (game/commands/stop/stop_command.h).
 */
#include "core/server.h"
#include "game/commands/stop/stop_command.h"

void StopCommand::run(Character c, CommandArgs &a) const
{
    c.log(0, "Unknown command #%s\n", a.arg[0]);
}
