/*
 * ProfCommand (game/commands/god_debug/prof/prof_command.h).
 */
#include "core/server.h"
#include "game/commands/god_debug/prof/prof_command.h"
#include "game/god/god.h"

void ProfCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    god_set_flag(Character(cn), Character(cn), CF_PROF);
}

const char *ProfCommand::summary() const
{
    return "toggle profiler reports";
}

const char *ProfCommand::detail() const
{
    return "Switches the profiler's reports to you on or off.";
}
