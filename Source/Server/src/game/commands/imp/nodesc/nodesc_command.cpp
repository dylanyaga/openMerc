/*
 * NodescCommand (game/commands/imp/nodesc/nodesc_command.h).
 */
#include "core/server.h"
#include "game/commands/imp/nodesc/nodesc_command.h"
#include "game/god/god.h"

void NodescCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_reset_description(Character(cn), Character(Character(cn).char_from_arg(arg[1])));
}

const char *NodescCommand::args() const
{
    return "<player>";
}

const char *NodescCommand::summary() const
{
    return "remove a description";
}

const char *NodescCommand::detail() const
{
    return "Replaces the player's description and stops them changing it; again to let them.";
}
