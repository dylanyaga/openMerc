/*
 * GreaterGodCommand (game/commands/greater_god/greater_god_command.h).
 */
#include "game/commands/greater_god/greater_god_command.h"

namespace {

constexpr HelpSection greater_god_section(7, "Greater gods:", 3);

} // namespace

const HelpSection *GreaterGodCommand::section() const
{
    return &greater_god_section;
}
