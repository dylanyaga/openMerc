/*
 * GoldCommand (game/commands/player/gold/gold_command.h).
 */
#include "core/server.h"
#include "game/commands/player/gold/gold_command.h"

namespace {

void do_gold(Character cn, int val)
{
    if (!cn.hand().empty()) {
        cn.log(0, "Please remove the item from your mouse cursor first.\n");
        return;
    }
    if (val < 1) {
        cn.log(0, "That's not very much, is it?\n");
        return;
    }
    val *= 100;
    if (val > cn->gold || val < 0) {
        cn.log(0, "You don't have that much gold!\n");
        return;
    }

    cn->gold -= val;
    cn.hand().hold_money(val);

    cn.update();

    cn.log(1, "You take %dG from your purse.\n", val / 100);
}

} // namespace

void GoldCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    auto &arg = a.arg;
    do_gold(Character(cn), atoi(arg[1]));
}

const char *GoldCommand::args() const
{
    return "<amount>";
}

const char *GoldCommand::summary() const
{
    return "gold from purse to hand";
}

const char *GoldCommand::detail() const
{
    return "Takes that many gold coins out of your purse onto your mouse cursor, to give to someone or drop. Your "
           "cursor must be empty.";
}
