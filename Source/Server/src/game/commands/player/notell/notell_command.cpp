/*
 * NotellCommand (game/commands/player/notell/notell_command.h).
 */
#include "core/server.h"
#include "game/commands/player/notell/notell_command.h"
#include "game/commands/command_steps.h"

namespace {

class NoTell final : public HearingToggle {
    unsigned long long flag() const override
    {
        return CF_NOTELL;
    }
    const char *on_text() const override
    {
        return "You will no longer hear people #tell you something.\n";
    }
    const char *off_text() const override
    {
        return "You will hear if people #tell you something.\n";
    }
    const char *name() const override
    {
        return "notell";
    }
};

} // namespace

void NotellCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    NoTell().toggle(Character(cn));
}

const char *NotellCommand::summary() const
{
    return "toggle hearing tells";
}

const char *NotellCommand::detail() const
{
    return "Switches hearing #tell off or on. Gods still get through.";
}
