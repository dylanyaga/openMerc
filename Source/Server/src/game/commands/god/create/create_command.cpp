/*
 * CreateCommand (game/commands/god/create/create_command.h).
 */
#include "core/server.h"
#include "game/commands/god/create/create_command.h"
#include "game/god/god.h"

void CreateCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_create(Character(cn), atoi(arg[1]));
}

const char *CreateCommand::args() const
{
    return "<template>";
}

const char *CreateCommand::summary() const
{
    return "make an item";
}

const char *CreateCommand::detail() const
{
    return "Puts a new item of that template (one that can be taken) in your backpack.";
}
