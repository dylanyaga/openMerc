/*
 * LookinvCommand (game/commands/greater_god/lookinv/lookinv_command.h).
 */
#include "core/server.h"
#include "game/commands/greater_god/lookinv/lookinv_command.h"
#include "game/god/god.h"

void LookinvCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    auto &arg = a.arg;
    InventoryLook().show(Character(cn), arg[1]);
}

const char *LookinvCommand::args() const
{
    return "<player>";
}

const char *LookinvCommand::summary() const
{
    return "a player's backpack";
}

const char *LookinvCommand::detail() const
{
    return "The items in the player's backpack, with their numbers (for #steal).";
}
