/*
 * PlayerCommand (game/commands/chat_command.h): the commands #help lists under
 * "Commands:" (everyone's).
 */
#ifndef OPENMERC_COMMANDS_PLAYER_PLAYER_COMMAND_H
#define OPENMERC_COMMANDS_PLAYER_PLAYER_COMMAND_H

#include "game/commands/chat_command.h"

class PlayerCommand : public ChatCommand {
  public:
    const HelpSection *section() const final;
};

#endif
