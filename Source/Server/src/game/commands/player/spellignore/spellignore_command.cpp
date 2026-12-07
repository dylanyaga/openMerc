/*
 * SpellignoreCommand (game/commands/player/spellignore/spellignore_command.h).
 */
#include "core/server.h"
#include "game/commands/player/spellignore/spellignore_command.h"

void SpellignoreCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    Character(cn).toggle_spellignore();
}

const char *SpellignoreCommand::summary() const
{
    return "don't fight back at spells";
}

const char *SpellignoreCommand::detail() const
{
    return "Switches whether a spell cast at you makes you fight back.";
}
