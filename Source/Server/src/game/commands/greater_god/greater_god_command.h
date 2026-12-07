/*
 * GreaterGodCommand (game/commands/chat_command.h): the commands #help lists under
 * "Greater gods:".
 */
#ifndef OPENMERC_COMMANDS_GREATER_GOD_GREATER_GOD_COMMAND_H
#define OPENMERC_COMMANDS_GREATER_GOD_GREATER_GOD_COMMAND_H

#include "game/commands/chat_command.h"

class GreaterGodCommand : public ChatCommand {
  public:
    const HelpSection *section() const final;
};

#endif
