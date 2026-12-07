/*
 * GiveCommand (game/commands/imp/give/give_command.h).
 */
#include "core/server.h"
#include "game/commands/imp/give/give_command.h"
#include "app/game_log.h"
#include "game/do.h"

namespace {

void do_god_give(Character cn, Character co)
{
    int in;

    in = cn.hand().item().nr();

    if (cn.hand().empty()) {
        cn.log(0, "You have nothing under your mouse cursor!\n");
        return;
    }
    if (!co.sane() || !co || co->used == USE_EMPTY) { /* "#give 0" gave it to the empty record 0 */
        cn.log(0, "No such character.\n");
        return;
    }

    if (!co.take(Item(in))) {
        cn.log(1, "god_give_char() returned error.\n");
        return;
    }
    cn.log(1, "%s given to %s.\n", Item(in)->name, co->name);
    chlog(cn.nr(), "IMP: Gave %s (t=%d) to %s (%d)", Item(in)->name, in, co->name, co.nr());
    cn.hand().clear();
}

} // namespace

void GiveCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    auto &arg = a.arg;
    do_god_give(Character(cn), Character(dbatoi(arg[1])));
}

const char *GiveCommand::args() const
{
    return "<char>";
}

const char *GiveCommand::summary() const
{
    return "give the held item";
}

const char *GiveCommand::detail() const
{
    return "Gives the item on your mouse cursor to the character.";
}
