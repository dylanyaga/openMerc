/*
 * PohLeaderCommand (game/commands/chat_command.h): the commands #help lists under
 * "Purple of Honour leader:".
 */
#ifndef OPENMERC_COMMANDS_POH_LEADER_POH_LEADER_COMMAND_H
#define OPENMERC_COMMANDS_POH_LEADER_POH_LEADER_COMMAND_H

#include "game/commands/chat_command.h"

class PohLeaderCommand : public ChatCommand {
  public:
    const HelpSection *section() const final;
};

#endif
