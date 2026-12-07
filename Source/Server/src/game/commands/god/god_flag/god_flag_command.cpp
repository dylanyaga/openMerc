/*
 * GodFlagCommand (game/commands/god/god_flag/god_flag_command.h).
 */
#include "core/server.h"
#include "game/commands/god/god_flag/god_flag_command.h"
#include "game/god/god.h"

void GodFlagCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_set_flag(Character(cn), Character(Character(cn).char_from_arg(arg[1])), CF_GOD);
}

const char *GodFlagCommand::args() const
{
    return "<player>";
}

const char *GodFlagCommand::summary() const
{
    return "toggle god rights";
}

const char *GodFlagCommand::detail() const
{
    return "Makes the player a god, or no longer one.";
}
