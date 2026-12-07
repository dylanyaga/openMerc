/*
 * CreatorFlagCommand (game/commands/greater_god/creator_flag/creator_flag_command.h).
 */
#include "core/server.h"
#include "game/commands/greater_god/creator_flag/creator_flag_command.h"
#include "game/god/god.h"

void CreatorFlagCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_set_flag(Character(cn), Character(Character(cn).char_from_arg(arg[1])), CF_CREATOR);
}

const char *CreatorFlagCommand::args() const
{
    return "<player>";
}

const char *CreatorFlagCommand::summary() const
{
    return "toggle creator rights";
}

const char *CreatorFlagCommand::detail() const
{
    return "Makes the player a creator, or no longer one.";
}
