/*
 * StaffCommand (game/commands/chat_command.h): the commands #help lists under
 * "Staff:".
 */
#ifndef OPENMERC_COMMANDS_STAFF_STAFF_COMMAND_H
#define OPENMERC_COMMANDS_STAFF_STAFF_COMMAND_H

#include "game/commands/chat_command.h"

class StaffCommand : public ChatCommand {
  public:
    const HelpSection *section() const final;
};

#endif
