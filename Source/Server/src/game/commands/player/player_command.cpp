/*
 * PlayerCommand (game/commands/player/player_command.h).
 */
#include "game/commands/player/player_command.h"

namespace {

constexpr HelpSection player_section(0, nullptr, 1);

} // namespace

const HelpSection *PlayerCommand::section() const
{
    return &player_section;
}
