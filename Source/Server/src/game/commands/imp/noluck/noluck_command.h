/*
 * NoluckCommand (game/commands/chat_command.h): #noluck.
 */
#ifndef OPENMERC_COMMANDS_IMP_NOLUCK_NOLUCK_COMMAND_H
#define OPENMERC_COMMANDS_IMP_NOLUCK_NOLUCK_COMMAND_H

#include "game/commands/imp/imp_command.h"

class NoluckCommand final : public ImpCommand {
  public:
    const char *name() const override
    {
        return "noluck";
    }
    Who who() const override
    {
        return Who::god_imp_usurp;
    }
    void run(Character c, CommandArgs &a) const override;
    const char *args() const override;
    const char *summary() const override;
    const char *detail() const override;
};

#endif
