/*
 * AllowCommand (game/commands/player/allow/allow_command.h).
 */
#include "core/server.h"
#include "game/commands/player/allow/allow_command.h"
#include "game/do.h"

namespace {

void do_allow(Character cn, Character co)
{
    cn->data[CHD_ALLOW] = co.nr();
    if (co) {
        cn.log(0, "%s is now allowed to access your grave.\n", co->name);
    } else {
        cn.log(0, "Nobody may now access your grave.\n");
    }
}

} // namespace

void AllowCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    auto &arg = a.arg;
    do_allow(Character(cn), Character(dbatoi(arg[1])));
}

const char *AllowCommand::args() const
{
    return "<player>";
}

const char *AllowCommand::summary() const
{
    return "who may loot your grave";
}

const char *AllowCommand::detail() const
{
    return "Lets that player take the items from your grave after you die. One player at a time; #allow alone allows "
           "nobody again.";
}
