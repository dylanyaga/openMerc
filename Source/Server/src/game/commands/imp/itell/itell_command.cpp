/*
 * ItellCommand (game/commands/imp/itell/itell_command.h).
 */
#include "core/server.h"
#include "game/commands/imp/itell/itell_command.h"
#include "app/game_log.h"

namespace {

void do_itell(Character cn, char *text)
{
    int co;

    if (!text) {
        cn.log(0, "Imp-Tell. Yes. imp-tell it will be. But what do you want to tell the other imps?\n");
        return;
    }

    if (cn.has(CF_SHUTUP)) {
        cn.log(0, "You try to imp-tell, but you only produce a croaking sound.\n");
        return;
    }

    if (cn.is_usurp() && Character(co = cn->data[CHD_USURP]).sane()) {
        game().announcer.imps(2, "%.30s (%.30s) imp-tells: \"%.170s\"\n", cn->name, Character(co)->name, text);
    } else {
        game().announcer.imps(2, "%.30s imp-tells: \"%.200s\"\n", cn->name, text);
    }

    if (cn.is_player()) {
        chlog(cn.nr(), "imp-tells \"%s\"", text);
    }
}

} // namespace

void ItellCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    auto &args = a.args;
    do_itell(Character(cn), args[0]);
}

const char *ItellCommand::args() const
{
    return "<text>";
}

const char *ItellCommand::summary() const
{
    return "tell all imps";
}

const char *ItellCommand::detail() const
{
    return "Sends the text to every imp and god.";
}
