/*
 * GodDebugCommand (game/commands/god_debug/god_debug_command.h).
 */
#include "game/commands/god_debug/god_debug_command.h"

namespace {

constexpr HelpSection god_debug_section(5, "Gods, for debugging:", 3);

} // namespace

const HelpSection *GodDebugCommand::section() const
{
    return &god_debug_section;
}
