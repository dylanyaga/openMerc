/*
 * PlayerPurpleCommand (game/commands/chat_command.h): #purple.
 */
#ifndef OPENMERC_COMMANDS_PLAYER_PLAYER_PURPLE_PLAYER_PURPLE_COMMAND_H
#define OPENMERC_COMMANDS_PLAYER_PLAYER_PURPLE_PLAYER_PURPLE_COMMAND_H

#include "game/commands/player/player_command.h"

class PlayerPurpleCommand final : public PlayerCommand {
  public:
    const char *name() const override
    {
        return "purple";
    }
    Who who() const override
    {
        return Who::player_not_god;
    }
    void run(Character c, CommandArgs &a) const override;
    const char *summary() const override;
    const char *detail() const override;
};

#endif
