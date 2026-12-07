/*
 * FightbackCommand (game/commands/chat_command.h): #fightback.
 */
#ifndef OPENMERC_COMMANDS_PLAYER_FIGHTBACK_FIGHTBACK_COMMAND_H
#define OPENMERC_COMMANDS_PLAYER_FIGHTBACK_FIGHTBACK_COMMAND_H

#include "game/commands/player/player_command.h"

class FightbackCommand final : public PlayerCommand {
  public:
    const char *name() const override
    {
        return "fightback";
    }
    Who who() const override
    {
        return Who::anyone;
    }
    void run(Character c, CommandArgs &a) const override;
    const char *summary() const override;
    const char *detail() const override;
};

#endif
