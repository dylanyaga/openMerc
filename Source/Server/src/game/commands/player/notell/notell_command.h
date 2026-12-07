/*
 * NotellCommand (game/commands/chat_command.h): #notell.
 */
#ifndef OPENMERC_COMMANDS_PLAYER_NOTELL_NOTELL_COMMAND_H
#define OPENMERC_COMMANDS_PLAYER_NOTELL_NOTELL_COMMAND_H

#include "game/commands/player/player_command.h"

class NotellCommand final : public PlayerCommand {
  public:
    const char *name() const override
    {
        return "notell";
    }
    Who who() const override
    {
        return Who::any_player;
    }
    void run(Character c, CommandArgs &a) const override;
    const char *summary() const override;
    const char *detail() const override;
};

#endif
