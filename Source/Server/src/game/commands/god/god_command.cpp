/*
 * GodCommand (game/commands/god/god_command.h).
 */
#include "game/commands/god/god_command.h"

namespace {

constexpr HelpSection god_section(4, "Gods:", 3);

} // namespace

const HelpSection *GodCommand::section() const
{
    return &god_section;
}
