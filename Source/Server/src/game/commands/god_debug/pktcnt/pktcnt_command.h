/*
 * PktcntCommand (game/commands/chat_command.h): #pktcnt.
 */
#ifndef OPENMERC_COMMANDS_GOD_DEBUG_PKTCNT_PKTCNT_COMMAND_H
#define OPENMERC_COMMANDS_GOD_DEBUG_PKTCNT_PKTCNT_COMMAND_H

#include "game/commands/god_debug/god_debug_command.h"

class PktcntCommand final : public GodDebugCommand {
  public:
    const char *name() const override
    {
        return "pktcnt";
    }
    Who who() const override
    {
        return Who::god;
    }
    void run(Character c, CommandArgs &a) const override;
    const char *summary() const override;
    const char *detail() const override;
};

#endif
