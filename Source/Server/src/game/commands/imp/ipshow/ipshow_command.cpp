/*
 * IpshowCommand (game/commands/imp/ipshow/ipshow_command.h).
 */
#include "core/server.h"
#include "game/commands/imp/ipshow/ipshow_command.h"
#include "game/do.h"

namespace {

void do_list_net(Character cn, Character co)
{
    int n;

    cn.log(1, "%s is know to log on from the following addresses:\n", co->name);

    for (n = 80; n < 90; n++) {
        cn.log(1, "%d.%d.%d.%d\n", co->data[n] & 255, (co->data[n] >> 8) & 255, (co->data[n] >> 16) & 255,
               (co->data[n] >> 24) & 255);
    }
}

} // namespace

void IpshowCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    auto &arg = a.arg;
    do_list_net(Character(cn), Character(dbatoi(arg[1])));
}

const char *IpshowCommand::args() const
{
    return "<player>";
}

const char *IpshowCommand::summary() const
{
    return "a player's addresses";
}

const char *IpshowCommand::detail() const
{
    return "The last addresses the player logged in from.";
}
