/*
 * ImpImmortalCommand (game/commands/chat_command.h): #immortal.
 */
#ifndef OPENMERC_COMMANDS_IMP_IMP_IMMORTAL_IMP_IMMORTAL_COMMAND_H
#define OPENMERC_COMMANDS_IMP_IMP_IMMORTAL_IMP_IMMORTAL_COMMAND_H

#include "game/commands/imp/imp_command.h"

class ImpImmortalCommand final : public ImpCommand {
  public:
    const char *name() const override
    {
        return "immortal";
    }
    Who who() const override
    {
        return Who::usurp;
    }
    void run(Character c, CommandArgs &a) const override;
    const char *summary() const override;
    const char *detail() const override;
};

#endif
