/*
 * ListgoldenCommand (game/commands/imp/listgolden/listgolden_command.h).
 */
#include "core/server.h"
#include "game/commands/imp/listgolden/listgolden_command.h"
#include "game/commands/command_steps.h"

void ListgoldenCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    do_list_all_flagged(Character(cn), CF_GOLDEN);
}

const char *ListgoldenCommand::summary() const
{
    return "show the golden list";
}

const char *ListgoldenCommand::detail() const
{
    return "The players on the golden list (#golden).";
}
