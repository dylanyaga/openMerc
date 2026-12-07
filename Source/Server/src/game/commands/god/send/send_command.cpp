/*
 * SendCommand (game/commands/god/send/send_command.h).
 */
#include "core/server.h"
#include "game/commands/god/send/send_command.h"
#include "game/do.h"
#include "game/god/god.h"

void SendCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_goto(Character(cn), Character(dbatoi(arg[1])), arg[2], arg[3]);
}

const char *SendCommand::args() const
{
    return "<char> <where>";
}

const char *SendCommand::summary() const
{
    return "teleport someone";
}

const char *SendCommand::detail() const
{
    return "#send <char> <char2> sends them to char2, #send <char> <x> <y> to a position.";
}
