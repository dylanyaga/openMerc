/*
 * DiffiCommand (game/commands/chat_command.h): #diffi.
 */
#ifndef OPENMERC_COMMANDS_GOD_DEBUG_DIFFI_DIFFI_COMMAND_H
#define OPENMERC_COMMANDS_GOD_DEBUG_DIFFI_DIFFI_COMMAND_H

#include "game/commands/god_debug/god_debug_command.h"

class DiffiCommand final : public GodDebugCommand {
  public:
    const char *name() const override
    {
        return "diffi";
    }
    Who who() const override
    {
        return Who::god;
    }
    void run(Character c, CommandArgs &a) const override;
    const char *args() const override;
    const char *summary() const override;
    const char *detail() const override;
};

#endif
