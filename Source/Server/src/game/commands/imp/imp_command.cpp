/*
 * ImpCommand (game/commands/imp/imp_command.h).
 */
#include "game/commands/imp/imp_command.h"

namespace {

constexpr HelpSection imp_section(3, "Imps:", 3);

} // namespace

const HelpSection *ImpCommand::section() const
{
    return &imp_section;
}
