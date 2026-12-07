/*
 * LookCommand (game/commands/staff/look/look_command.h).
 */
#include "core/server.h"
#include "game/commands/staff/look/look_command.h"

void LookCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    auto &arg = a.arg;
    Character(cn).look_at(Character(Character(cn).char_from_arg(arg[1])), 1, 0, 0);
}

const char *LookCommand::args() const
{
    return "[<char>]";
}

const char *LookCommand::summary() const
{
    return "look at a character";
}

const char *LookCommand::detail() const
{
    return "Shows the character as if you clicked on them, from anywhere.";
}
