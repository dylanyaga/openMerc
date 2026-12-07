/*
 * CreatorCommand (game/commands/creator/creator_command.h).
 */
#include "game/commands/creator/creator_command.h"

namespace {

constexpr HelpSection creator_section(6, "Creators:", 3);

} // namespace

const HelpSection *CreatorCommand::section() const
{
    return &creator_section;
}
