/*
 * EnemyCommand (game/commands/imp/enemy/enemy_command.h).
 */
#include "core/server.h"
#include "game/commands/imp/enemy/enemy_command.h"
#include "game/god/god.h"

void EnemyCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    auto &arg = a.arg;
    do_enemy(Character(cn), arg[1], arg[2]);
}

const char *EnemyCommand::args() const
{
    return "<NPC> [<char>]";
}

const char *EnemyCommand::summary() const
{
    return "make an NPC fight";
}

const char *EnemyCommand::detail() const
{
    return "The NPC attacks the character, or stops if it already was its enemy. #enemy <NPC> alone lists its "
           "enemies.";
}
