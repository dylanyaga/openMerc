/*
 * BalanceCommand (game/commands/chat_command.h): #balance.
 */
#ifndef OPENMERC_COMMANDS_PLAYER_BALANCE_BALANCE_COMMAND_H
#define OPENMERC_COMMANDS_PLAYER_BALANCE_BALANCE_COMMAND_H

#include "game/commands/player/player_command.h"

class BalanceCommand final : public PlayerCommand {
  public:
    const char *name() const override
    {
        return "balance";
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
