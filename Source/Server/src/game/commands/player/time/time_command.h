/*
 * TimeCommand (game/commands/chat_command.h): #time.
 */
#ifndef OPENMERC_COMMANDS_PLAYER_TIME_TIME_COMMAND_H
#define OPENMERC_COMMANDS_PLAYER_TIME_TIME_COMMAND_H

#include "game/commands/player/player_command.h"

class TimeCommand final : public PlayerCommand {
  public:
    const char *name() const override
    {
        return "time";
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
