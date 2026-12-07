/*
 * GoldCommand (game/commands/chat_command.h): #gold.
 */
#ifndef OPENMERC_COMMANDS_PLAYER_GOLD_GOLD_COMMAND_H
#define OPENMERC_COMMANDS_PLAYER_GOLD_GOLD_COMMAND_H

#include "game/commands/player/player_command.h"

class GoldCommand final : public PlayerCommand {
  public:
    const char *name() const override
    {
        return "gold";
    }
    Who who() const override
    {
        return Who::anyone;
    }
    void run(Character c, CommandArgs &a) const override;
    const char *args() const override;
    const char *summary() const override;
    const char *detail() const override;
};

#endif
