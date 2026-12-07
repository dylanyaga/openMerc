/*
 * GotoCommand (game/commands/imp/goto/goto_command.h).
 */
#include "core/server.h"
#include "game/commands/imp/goto/goto_command.h"
#include "game/god/god.h"

void GotoCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_goto(Character(cn), Character(cn), arg[1], arg[2]);
}

const char *GotoCommand::args() const
{
    return "<where>";
}

const char *GotoCommand::summary() const
{
    return "go to a char or place";
}

const char *GotoCommand::detail() const
{
    return "#goto <char> goes to the character, #goto <x> <y> to a position, #goto n|e|s|w <steps> that far in that "
           "direction.";
}
