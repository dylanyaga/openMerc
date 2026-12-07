/*
 * FollowCommand (game/commands/chat_command.h): #follow.
 */
#ifndef OPENMERC_COMMANDS_PLAYER_FOLLOW_FOLLOW_COMMAND_H
#define OPENMERC_COMMANDS_PLAYER_FOLLOW_FOLLOW_COMMAND_H

#include "game/commands/player/player_command.h"

class FollowCommand final : public PlayerCommand {
  public:
    const char *name() const override
    {
        return "follow";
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
