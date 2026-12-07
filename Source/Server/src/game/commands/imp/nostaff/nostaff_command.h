/*
 * NostaffCommand (game/commands/chat_command.h): #nostaff.
 */
#ifndef OPENMERC_COMMANDS_IMP_NOSTAFF_NOSTAFF_COMMAND_H
#define OPENMERC_COMMANDS_IMP_NOSTAFF_NOSTAFF_COMMAND_H

#include "game/commands/imp/imp_command.h"

class NostaffCommand final : public ImpCommand {
  public:
    const char *name() const override
    {
        return "nostaff";
    }
    Who who() const override
    {
        return Who::god_imp_usurp;
    }
    void run(Character c, CommandArgs &a) const override;
    const char *summary() const override;
    const char *detail() const override;
};

#endif
