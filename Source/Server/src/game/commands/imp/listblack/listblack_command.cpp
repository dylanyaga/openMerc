/*
 * ListblackCommand (game/commands/imp/listblack/listblack_command.h).
 */
#include "core/server.h"
#include "game/commands/imp/listblack/listblack_command.h"
#include "game/commands/command_steps.h"

void ListblackCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    do_list_all_flagged(Character(cn), CF_BLACK);
}

const char *ListblackCommand::summary() const
{
    return "show the black list";
}

const char *ListblackCommand::detail() const
{
    return "The players on the black list (#black).";
}
