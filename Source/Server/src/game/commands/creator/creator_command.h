/*
 * CreatorCommand (game/commands/chat_command.h): the commands #help lists under
 * "Creators:".
 */
#ifndef OPENMERC_COMMANDS_CREATOR_CREATOR_COMMAND_H
#define OPENMERC_COMMANDS_CREATOR_CREATOR_COMMAND_H

#include "game/commands/chat_command.h"

class CreatorCommand : public ChatCommand {
  public:
    const HelpSection *section() const final;
};

#endif
