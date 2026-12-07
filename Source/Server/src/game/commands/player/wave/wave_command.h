/*
 * WaveCommand (game/commands/chat_command.h): #wave.
 */
#ifndef OPENMERC_COMMANDS_PLAYER_WAVE_WAVE_COMMAND_H
#define OPENMERC_COMMANDS_PLAYER_WAVE_WAVE_COMMAND_H

#include "game/commands/player/player_command.h"

class WaveCommand final : public PlayerCommand {
  public:
    const char *name() const override
    {
        return "wave";
    }
    Who who() const override
    {
        return Who::not_shutup;
    }
    void run(Character c, CommandArgs &a) const override;
    const char *summary() const override;
    const char *detail() const override;
};

#endif
