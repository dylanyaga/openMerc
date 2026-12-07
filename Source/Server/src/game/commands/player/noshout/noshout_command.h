/*
 * NoshoutCommand (game/commands/chat_command.h): #noshout.
 */
#ifndef OPENMERC_COMMANDS_PLAYER_NOSHOUT_NOSHOUT_COMMAND_H
#define OPENMERC_COMMANDS_PLAYER_NOSHOUT_NOSHOUT_COMMAND_H

#include "game/commands/player/player_command.h"

class NoshoutCommand final : public PlayerCommand {
  public:
    const char *name() const override
    {
        return "noshout";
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
