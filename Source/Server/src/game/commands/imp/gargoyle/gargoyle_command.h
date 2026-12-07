/*
 * GargoyleCommand (game/commands/chat_command.h): #gargoyle.
 */
#ifndef OPENMERC_COMMANDS_IMP_GARGOYLE_GARGOYLE_COMMAND_H
#define OPENMERC_COMMANDS_IMP_GARGOYLE_GARGOYLE_COMMAND_H

#include "game/commands/imp/imp_command.h"

class GargoyleCommand final : public ImpCommand {
  public:
    const char *name() const override
    {
        return "gargoyle";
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
