/*
 * GtellCommand (game/commands/player/gtell/gtell_command.h).
 */
#include "core/server.h"
#include "game/commands/player/gtell/gtell_command.h"
#include "app/game_log.h"

namespace {

void do_gtell(Character cn, char *text)
{
    int n, co, found = 0;

    if (!text) {
        cn.log(0, "Group-Tell. Yes. group-tell it will be. But what do you want to tell the other group members?\n");
        return;
    }

    if (cn.has(CF_SHUTUP)) {
        cn.log(0, "You try to group-tell, but you only produce a croaking sound.\n");
        return;
    }

    for (n = CHD_MINGROUP; n <= CHD_MAXGROUP; n++) {
        if ((co = cn->data[n])) {
            if (!Character(co).has_in_group(cn)) {
                cn->data[n] = 0; // throw out defunct group member
            } else {
                Character(co).log(2, "%s group-tells: \"%s\"\n", cn->name, text);
                found = 1;
            }
        }
    }
    if (found) {
        cn.log(2, "Told the group: \"%s\"\n", text);
        if (cn.is_player()) {
            chlog(cn.nr(), "group-tells \"%s\"", text);
        }
    } else {
        cn.log(0, "You don't have a group to talk to!\n");
    }
}

} // namespace

void GtellCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    auto &args = a.args;
    do_gtell(Character(cn), args[0]);
}

const char *GtellCommand::args() const
{
    return "<text>";
}

const char *GtellCommand::summary() const
{
    return "tell your group";
}

const char *GtellCommand::detail() const
{
    return "Sends the text to everyone in your group (#group).";
}
