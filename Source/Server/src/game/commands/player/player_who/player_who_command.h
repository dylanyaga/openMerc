/*
 * PlayerWhoCommand (game/commands/chat_command.h): #who.
 */
#ifndef OPENMERC_COMMANDS_PLAYER_PLAYER_WHO_PLAYER_WHO_COMMAND_H
#define OPENMERC_COMMANDS_PLAYER_PLAYER_WHO_PLAYER_WHO_COMMAND_H

#include "game/commands/player/player_command.h"

class PlayerWhoCommand final : public PlayerCommand {
  public:
    const char *name() const override
    {
        return "who";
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
