/*
 * EraseCommand (game/commands/god/erase/erase_command.h).
 */
#include "core/server.h"
#include "game/commands/god/erase/erase_command.h"
#include "game/do.h"
#include "game/god/god.h"

void EraseCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_erase(Character(cn), Character(dbatoi(arg[1])), 0);
}

const char *EraseCommand::args() const
{
    return "<NPC>";
}

const char *EraseCommand::summary() const
{
    return "kill an NPC";
}

const char *EraseCommand::detail() const
{
    return "The NPC dies at once. For players use #perase.";
}
