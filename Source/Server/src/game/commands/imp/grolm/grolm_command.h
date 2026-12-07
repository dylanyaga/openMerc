/*
 * GrolmCommand (game/commands/chat_command.h): #grolm.
 */
#ifndef OPENMERC_COMMANDS_IMP_GROLM_GROLM_COMMAND_H
#define OPENMERC_COMMANDS_IMP_GROLM_GROLM_COMMAND_H

#include "game/commands/imp/imp_command.h"

class GrolmCommand final : public ImpCommand {
  public:
    const char *name() const override
    {
        return "grolm";
    }
    Who who() const override
    {
        return Who::god_imp;
    }
    void run(Character c, CommandArgs &a) const override;
    const char *summary() const override;
    const char *detail() const override;
};

#endif
