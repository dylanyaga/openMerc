/*
 * NpclistCommand (game/commands/imp/npclist/npclist_command.h).
 */
#include "core/server.h"
#include "game/commands/imp/npclist/npclist_command.h"
#include "core/helper.h"

namespace {

void do_npclist(Character cn, char *name)
{
    int n, foundalive = 0, foundtemp = 0;

    if (!name) {
        cn.log(0, "Gimme a name to work with, dude!\n");
        return;
    }
    if (strlen(name) < 3 || strlen(name) > 35) {
        cn.log(0, "What kind of name is that, dude?\n");
        return;
    }

    for (Character co : Character::all()) {
        if (co.is_player()) {
            continue;
        }
        if (!strstr(co->name, name)) {
            continue;
        }

        foundalive++;

        cn.log(1, "C%4d %-20.20s %.20s\n", co.nr(), co->name, co->description);
    }
    for (n = 1; n < MAXTCHARS; n++) {
        if (!CharTemplate(n)->used) {
            continue;
        }
        if (CharTemplate(n)->flags & CF_PLAYER) {
            continue;
        }
        if (!strstr(CharTemplate(n)->name, name)) {
            continue;
        }

        foundtemp++;

        cn.log(1, "T%4d %-20.20s %.20s\n", n, CharTemplate(n)->name, CharTemplate(n)->description);
    }

    if (foundalive || foundtemp) {
        cn.log(1, " \n");
    }
    cn.log(1, "%d characters, %d templates by that name\n", foundalive, foundtemp);
}

} // namespace

void NpclistCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    auto &args = a.args;
    do_npclist(Character(cn), args[0]);
}

const char *NpclistCommand::args() const
{
    return "<name>";
}

const char *NpclistCommand::summary() const
{
    return "find NPCs by name";
}

const char *NpclistCommand::detail() const
{
    return "NPCs (C) and NPC templates (T) whose name contains the text (3 to 35 characters), with their numbers.";
}
