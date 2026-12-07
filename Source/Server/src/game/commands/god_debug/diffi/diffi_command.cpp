/*
 * DiffiCommand (game/commands/god_debug/diffi/diffi_command.h).
 */
#include "core/server.h"
#include "game/commands/god_debug/diffi/diffi_command.h"

void DiffiCommand::run(Character c, CommandArgs &a) const
{
    auto &arg = a.arg;
    game().builder.set_level(atoi(arg[1]));
}

const char *DiffiCommand::args() const
{
    return "<level>";
}

const char *DiffiCommand::summary() const
{
    return "level of new pentagrams";
}

const char *DiffiCommand::detail() const
{
    return "The level pentagrams placed in build mode get (21 until set).";
}
