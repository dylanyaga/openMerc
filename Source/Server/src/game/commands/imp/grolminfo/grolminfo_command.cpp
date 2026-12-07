/*
 * GrolminfoCommand (game/commands/imp/grolminfo/grolminfo_command.h).
 */
#include "core/server.h"
#include "game/commands/imp/grolminfo/grolminfo_command.h"
#include "game/god/god.h"

void GrolminfoCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    god_grolm_info(Character(cn));
}

const char *GrolminfoCommand::summary() const
{
    return "the grolm runner's state";
}

const char *GrolminfoCommand::detail() const
{
    return "Where Grolmy the runner is (at home, out, coming back), its runs and the minutes since it was home.";
}
