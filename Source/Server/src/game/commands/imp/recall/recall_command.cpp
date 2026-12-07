/*
 * RecallCommand (game/commands/imp/recall/recall_command.h).
 */
#include "core/server.h"
#include "game/commands/imp/recall/recall_command.h"
#include "game/god/god.h"

void RecallCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    god_goto(Character(cn), Character(cn), "512", "512");
}

const char *RecallCommand::summary() const
{
    return "go to the temple";
}

const char *RecallCommand::detail() const
{
    return "Takes you to the temple at 512,512.";
}
