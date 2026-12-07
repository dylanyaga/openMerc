/*
 * TimeCommand (game/commands/player/time/time_command.h).
 */
#include "core/server.h"
#include "game/commands/player/time/time_command.h"

void TimeCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    Character(cn).show_time();
}

const char *TimeCommand::summary() const
{
    return "Astonian date and time";
}

const char *TimeCommand::detail() const
{
    return "The time and date in Astonia.";
}
