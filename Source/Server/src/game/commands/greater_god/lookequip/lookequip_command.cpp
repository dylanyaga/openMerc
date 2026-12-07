/*
 * LookequipCommand (game/commands/greater_god/lookequip/lookequip_command.h).
 */
#include "core/server.h"
#include "game/commands/greater_god/lookequip/lookequip_command.h"
#include "game/god/god.h"

void LookequipCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    auto &arg = a.arg;
    EquipmentLook().show(Character(cn), arg[1]);
}

const char *LookequipCommand::args() const
{
    return "<player>";
}

const char *LookequipCommand::summary() const
{
    return "a player's worn items";
}

const char *LookequipCommand::detail() const
{
    return "The items the player wears, with their numbers (for #steal).";
}
