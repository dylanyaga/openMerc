/*
 * BowCommand (game/commands/player/bow/bow_command.h).
 */
#include "core/server.h"
#include "game/commands/player/bow/bow_command.h"

void BowCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    Character(cn)->misc_action = DR_BOW;
}

const char *BowCommand::summary() const
{
    return "you bow";
}

const char *BowCommand::detail() const
{
    return "You bow. Not while the gods keep you quiet.";
}
