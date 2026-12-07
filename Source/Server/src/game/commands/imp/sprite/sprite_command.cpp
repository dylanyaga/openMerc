/*
 * SpriteCommand (game/commands/imp/sprite/sprite_command.h).
 */
#include "core/server.h"
#include "game/commands/imp/sprite/sprite_command.h"
#include "game/do.h"
#include "game/god/god.h"

void SpriteCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_spritechange(Character(cn), Character(dbatoi(arg[1])), atoi(arg[2]));
}

const char *SpriteCommand::args() const
{
    return "<char> <0-31>";
}

const char *SpriteCommand::summary() const
{
    return "change an NPC's look";
}

const char *SpriteCommand::detail() const
{
    return "Gives the character another sprite set (not 14, which is world graphics). Gods may change players too.";
}
