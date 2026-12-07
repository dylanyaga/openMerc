/*
 * ImpCommand (game/commands/chat_command.h): the commands #help lists under
 * "Imps:".
 */
#ifndef OPENMERC_COMMANDS_IMP_IMP_COMMAND_H
#define OPENMERC_COMMANDS_IMP_IMP_COMMAND_H

#include "game/commands/chat_command.h"

class ImpCommand : public ChatCommand {
  public:
    const HelpSection *section() const final;
};

#endif
