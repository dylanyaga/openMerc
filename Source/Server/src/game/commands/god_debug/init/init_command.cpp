/*
 * InitCommand (game/commands/god_debug/init/init_command.h).
 */
#include "core/server.h"
#include "game/commands/god_debug/init/init_command.h"

void InitCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    game().names.load_names();
    game().names.load_words();
    Character(cn).log(1, "Done.\n");
}

const char *InitCommand::summary() const
{
    return "reload the name filters";
}

const char *InitCommand::detail() const
{
    return "Reads the bad-names and bad-words lists again.";
}
