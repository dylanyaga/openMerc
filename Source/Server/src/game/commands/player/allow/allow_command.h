/*
 * AllowCommand (game/commands/chat_command.h): #allow.
 */
#ifndef OPENMERC_COMMANDS_PLAYER_ALLOW_ALLOW_COMMAND_H
#define OPENMERC_COMMANDS_PLAYER_ALLOW_ALLOW_COMMAND_H

#include "game/commands/player/player_command.h"

class AllowCommand final : public PlayerCommand {
  public:
    const char *name() const override
    {
        return "allow";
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
