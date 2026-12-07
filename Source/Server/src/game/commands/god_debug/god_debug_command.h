/*
 * GodDebugCommand (game/commands/chat_command.h): the commands #help lists under
 * "Gods, for debugging:".
 */
#ifndef OPENMERC_COMMANDS_GOD_DEBUG_GOD_DEBUG_COMMAND_H
#define OPENMERC_COMMANDS_GOD_DEBUG_GOD_DEBUG_COMMAND_H

#include "game/commands/chat_command.h"

class GodDebugCommand : public ChatCommand {
  public:
    const HelpSection *section() const final;
};

#endif
