/*
 * NostaffCommand (game/commands/imp/nostaff/nostaff_command.h).
 */
#include "core/server.h"
#include "game/commands/imp/nostaff/nostaff_command.h"
#include "game/commands/command_steps.h"

namespace {

class NoStaff final : public HearingToggle {
    unsigned long long flag() const override
    {
        return CF_NOSTAFF;
    }
    const char *on_text() const override
    {
        return "You will no longer hear people using #stell.\n";
    }
    const char *off_text() const override
    {
        return "You will hear people using #stell.\n";
    }
    const char *name() const override
    {
        return "nostaff";
    }
};

} // namespace

void NostaffCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    NoStaff().toggle(Character(cn));
}

const char *NostaffCommand::summary() const
{
    return "toggle hearing #stell";
}

const char *NostaffCommand::detail() const
{
    return "Switches hearing #stell off or on.";
}
