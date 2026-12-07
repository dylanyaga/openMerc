/*
 * LagCommand (game/commands/chat_command.h): #lag.
 */
#ifndef OPENMERC_COMMANDS_PLAYER_LAG_LAG_COMMAND_H
#define OPENMERC_COMMANDS_PLAYER_LAG_LAG_COMMAND_H

#include "game/commands/player/player_command.h"

class LagCommand final : public PlayerCommand {
  public:
    const char *name() const override
    {
        return "lag";
    }
    Who who() const override
    {
        return Who::any_player;
    }
    void run(Character c, CommandArgs &a) const override;
    const char *args() const override;
    const char *summary() const override;
    const char *detail() const override;
};

#endif
