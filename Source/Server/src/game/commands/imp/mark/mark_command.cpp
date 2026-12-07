/*
 * MarkCommand (game/commands/imp/mark/mark_command.h).
 */
#include "core/server.h"
#include "game/commands/imp/mark/mark_command.h"
#include "core/helper.h"
#include "game/do.h"

namespace {

void do_mark(Character cn, Character co, char *msg)
{
    if (!(co.sane() && co.is_player())) {
        cn.log(0, "That's not a player\n");
        return;
    }

    if (!msg) {
        cn.log(1, "Removed mark \"%s\" from %s\n", co->text[3], co->name);
        co->text[3][0] = 0;
        return;
    } else {
        strncpy(co->text[3], msg, 159);
        co->text[3][159] = 0;
        cn.log(1, "Marked %s with \"%s\"\n", co->name, co->text[3]);
        return;
    }
}

} // namespace

void MarkCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    auto &arg = a.arg;
    auto &args = a.args;
    do_mark(Character(cn), Character(dbatoi(arg[1])), args[1]);
}

const char *MarkCommand::args() const
{
    return "<player> [<text>]";
}

const char *MarkCommand::summary() const
{
    return "a note on a player";
}

const char *MarkCommand::detail() const
{
    return "Keeps a note on the player for the gods; #mark <player> alone removes it.";
}
