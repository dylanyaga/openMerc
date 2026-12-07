/*
 * StealCommand (game/commands/greater_god/steal/steal_command.h).
 */
#include "core/server.h"
#include "game/commands/greater_god/steal/steal_command.h"
#include "game/god/god.h"

void StealCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_steal(Character(cn), arg[1], arg[2]);
}

const char *StealCommand::args() const
{
    return "<player> <item>";
}

const char *StealCommand::summary() const
{
    return "take a player's item";
}

const char *StealCommand::detail() const
{
    return "Moves the item (its number from #lookinv, #lookdepot or #lookequip) into your backpack.";
}
