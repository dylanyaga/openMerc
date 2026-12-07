/*
 * GodCommand (game/commands/chat_command.h): the commands #help lists under
 * "Gods:".
 */
#ifndef OPENMERC_COMMANDS_GOD_GOD_COMMAND_H
#define OPENMERC_COMMANDS_GOD_GOD_COMMAND_H

#include "game/commands/chat_command.h"

class GodCommand : public ChatCommand {
  public:
    const HelpSection *section() const final;
};

#endif
