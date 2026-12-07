/*
 * StatCommand (game/commands/god_debug/stat/stat_command.h).
 */
#include "core/server.h"
#include "game/commands/god_debug/stat/stat_command.h"

namespace {

void do_stat(Character cn)
{
    cn.log(2, "items: %d/%d\n", globals()->item_cnt, MAXITEM);
    cn.log(2, "chars: %d/%d\n", globals()->character_cnt, MAXCHARS);
    cn.log(2, "effes: %d/%d\n", globals()->effect_cnt, MAXEFFECT);

    cn.log(2, "newmoon=%d\n", globals()->newmoon);
    cn.log(2, "fullmoon=%d\n", globals()->fullmoon);
    cn.log(2, "mdday=%d (%%28=%d)\n", globals()->mdday, globals()->mdday % 28);

    cn.log(2, "mayhem=%s, looting=%s, close=%s, cap=%s, speedy=%s\n", globals()->flags & GF_MAYHEM ? "yes" : "no",
           globals()->flags & GF_LOOTING ? "yes" : "no", globals()->flags & GF_CLOSEENEMY ? "yes" : "no",
           globals()->flags & GF_CAP ? "yes" : "no", globals()->flags & GF_SPEEDY ? "yes" : "no");
}

} // namespace

void StatCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    do_stat(Character(cn));
}

const char *StatCommand::summary() const
{
    return "server counts and flags";
}

const char *StatCommand::detail() const
{
    return "Items, characters and effects in use, the moon, and the world flags.";
}
