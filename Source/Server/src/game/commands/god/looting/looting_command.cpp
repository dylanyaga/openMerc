/*
 * LootingCommand (game/commands/god/looting/looting_command.h).
 */
#include "core/server.h"
#include "game/commands/god/looting/looting_command.h"
#include "game/god/god.h"

void LootingCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    god_set_gflag(Character(cn), GF_LOOTING);
}

const char *LootingCommand::summary() const
{
    return "toggle grave looting";
}

const char *LootingCommand::detail() const
{
    return "When on, evil NPCs loot players' graves.";
}
