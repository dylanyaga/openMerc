/*
 * UniqueCommand (game/commands/god/unique/unique_command.h).
 */
#include "core/server.h"
#include "game/commands/god/unique/unique_command.h"
#include "game/god/god.h"

void UniqueCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    god_unique(Character(cn));
}

const char *UniqueCommand::summary() const
{
    return "who holds the unique items";
}

const char *UniqueCommand::detail() const
{
    return "The unique items and who holds each of them.";
}
