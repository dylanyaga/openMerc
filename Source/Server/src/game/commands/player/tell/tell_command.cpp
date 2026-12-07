/*
 * TellCommand (game/commands/player/tell/tell_command.h).
 */
#include "core/server.h"
#include "game/commands/player/tell/tell_command.h"
#include "app/game_log.h"

namespace {

void do_tell(Character cn, char *con, char *text)
{
    int co;
    char buf[256];

    if (cn.has(CF_SHUTUP)) {
        cn.log(0, "You try to speak, but you only produce a croaking sound.\n");
        return;
    }

    co = Character::find(con).nr();
    if (!co) {
        cn.log(0, "Unknown name: %s\n", con);
        return;
    }
    if (!Character(co).is_player() || Character(co)->used != USE_ACTIVE ||
        (Character(co).is_invisible() && cn.invis_level() < Character(co).invis_level()) ||
        (!cn.is_god() && (Character(co).has(CF_NOTELL) || cn.ignored_by(Character(co), 0)))) {
        cn.log(0, "%s is not listening\n", Character(co)->name);
        return;
    }

    /* CS, 991127: Support for AFK <message> */
    if (Character(co)->data[CHD_AFK]) {
        if (Character(co)->text[0][0]) {
            cn.log(0, "%s is away from keyboard; Message:\n", Character(co)->name);
            cn.log(3, "  \"%s\"\n", Character(co)->text[0]);
        } else {
            cn.log(0, "%s is away from keyboard.\n", Character(co)->name);
        }
    }

    if (!text) {
        cn.log(0, "I understand that you want to tell %s something. But what?\n", Character(co)->name);
        return;
    }

    if (cn.is_invisible() && cn.invis_level() > Character(co).invis_level()) {
        sprintf(buf, "Somebody tells you: \"%.200s\"\n", text);
    } else {
        sprintf(buf, "%s tells you: \"%.200s\"\n", cn->name, text);
    }
    Character(co).log(3, "%s", buf);

    cn.log(1, "Told %s: \"%.200s\"\n", Character(co)->name, text);

    if (cn.nr() == co) {
        cn.log(1, "Do you like talking to yourself?\n");
    }

    if (cn.is_player()) {
        chlog(cn.nr(), "Told %s: \"%s\"", Character(co)->name, text);
    }
}

} // namespace

void TellCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    auto &arg = a.arg;
    auto &args = a.args;
    do_tell(Character(cn), arg[1], args[1]);
}

const char *TellCommand::args() const
{
    return "<player> <text>";
}

const char *TellCommand::summary() const
{
    return "tell a player privately";
}

const char *TellCommand::detail() const
{
    return "Only that player reads it. Tells you if they are away (#afk).";
}
