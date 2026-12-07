/*
 * PlayerPasswordCommand (game/commands/chat_command.h): #password.
 */
#ifndef OPENMERC_COMMANDS_PLAYER_PLAYER_PASSWORD_PLAYER_PASSWORD_COMMAND_H
#define OPENMERC_COMMANDS_PLAYER_PLAYER_PASSWORD_PLAYER_PASSWORD_COMMAND_H

#include "game/commands/player/player_command.h"

class PlayerPasswordCommand final : public PlayerCommand {
  public:
    const char *name() const override
    {
        return "password";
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
