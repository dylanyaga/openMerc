/*
 * TellCommand (game/commands/chat_command.h): #tell.
 */
#ifndef OPENMERC_COMMANDS_PLAYER_TELL_TELL_COMMAND_H
#define OPENMERC_COMMANDS_PLAYER_TELL_TELL_COMMAND_H

#include "game/commands/player/player_command.h"

class TellCommand final : public PlayerCommand {
  public:
    const char *name() const override
    {
        return "tell";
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
