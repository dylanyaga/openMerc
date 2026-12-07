/*
 * FollowCommand (game/commands/player/follow/follow_command.h).
 */
#include "core/server.h"
#include "game/commands/player/follow/follow_command.h"

namespace {

void do_follow(Character cn, char *name)
{
    int co;

    if (name[0] == 0) {
        if ((co = cn->data[CHD_FOLLOWING]) != 0) {
            cn.log(1, "You're following %s; type '#follow self' to stop.\n", Character(co)->name);
        } else {
            cn.log(1, "You're not following anyone.\n");
        }
        return;
    }
    co = cn.find_named(name).nr();
    if (!co) {
        cn.log(0, "Sorry, I cannot find %s.\n", name);
        return;
    }
    if (co == cn.nr()) {
        cn.log(1, "Now following no one.\n");
        cn->data[CHD_FOLLOWING] = 0;
        cn->goto_x = 0;
        return;
    }
    /* CS, 991127: No #FOLLOW of invisible Imps */
    if (Character(co).has(CF_INVISIBLE | CF_NOWHO) && Character(co).invis_level() > cn.invis_level()) {
        cn.log(0, "Sorry, I cannot find %s.\n", name);
        return;
    }
    cn->data[CHD_FOLLOWING] = co;
    cn.log(1, "Now following %s.\n", Character(co)->name);
}

} // namespace

void FollowCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    auto &arg = a.arg;
    do_follow(Character(cn), arg[1]);
}

const char *FollowCommand::args() const
{
    return "<player>|self";
}

const char *FollowCommand::summary() const
{
    return "walk after a player";
}

const char *FollowCommand::detail() const
{
    return "You walk after that player wherever they go. #follow self stops; #follow alone says whom you follow.";
}
