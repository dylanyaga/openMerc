/*
 * StellCommand (game/commands/staff/stell/stell_command.h).
 */
#include "core/server.h"
#include "game/commands/staff/stell/stell_command.h"
#include "app/game_log.h"

namespace {

void do_stell(Character cn, char *text)
{
    if (!text) {
        cn.log(0, "Staff-Tell. Yes. staff-tell it will be. But what do you want to tell the other staff members?\n");
        return;
    }

    if (cn.has(CF_SHUTUP)) {
        cn.log(0, "You try to staff-tell, but you only produce a croaking sound.\n");
        return;
    }

    game().announcer.staff(2, "%.30s staff-tells: \"%.200s\"\n", cn->name, text);

    if (cn.is_player()) {
        chlog(cn.nr(), "staff-tells \"%s\"", text);
    }
}

} // namespace

void StellCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    auto &args = a.args;
    do_stell(Character(cn), args[0]);
}

const char *StellCommand::args() const
{
    return "<text>";
}

const char *StellCommand::summary() const
{
    return "tell all staff";
}

const char *StellCommand::detail() const
{
    return "Sends the text to every staff member, imp and god (unless they turned it off with #nostaff).";
}
