/*
 * StopCommand (game/commands/chat_command.h): a guard in the command
 * order: a word it matches is an unknown command, whatever comes after it
 * (#eras is not #erase, #s is not #shout). Not listed, no help.
 */
#ifndef OPENMERC_COMMANDS_STOP_STOP_COMMAND_H
#define OPENMERC_COMMANDS_STOP_STOP_COMMAND_H

#include "game/commands/chat_command.h"

class StopCommand final : public ChatCommand {
  public:
    constexpr StopCommand(const char *name, Who who) : name_(name), who_(who)
    {}
    const char *name() const override
    {
        return name_;
    }
    Who who() const override
    {
        return who_;
    }
    /* "Unknown command #<word>" */
    void run(Character c, CommandArgs &a) const override;
    const HelpSection *section() const override
    {
        return nullptr;
    }

  private:
    const char *name_;
    Who who_;
};

#endif
