/*
 * CautionCommand (game/commands/staff/caution/caution_command.h).
 */
#include "core/server.h"
#include "game/commands/staff/caution/caution_command.h"

void CautionCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    auto &args = a.args;
    game().announcer.caution(Character(cn), Character(cn), "%s\n", args[0]);
}

const char *CautionCommand::args() const
{
    return "<text>";
}

const char *CautionCommand::summary() const
{
    return "warning to all players";
}

const char *CautionCommand::detail() const
{
    return "Every player reads the text, in red.";
}
