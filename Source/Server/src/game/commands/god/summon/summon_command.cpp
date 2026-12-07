/*
 * SummonCommand (game/commands/god/summon/summon_command.h).
 */
#include "core/server.h"
#include "game/commands/god/summon/summon_command.h"
#include "game/god/god.h"

void SummonCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_summon(Character(cn), arg[1], arg[2], arg[3]);
}

const char *SummonCommand::args() const
{
    return "<name> [<rank> [<n>]]";
}

const char *SummonCommand::summary() const
{
    return "fetch a char";
}

const char *SummonCommand::detail() const
{
    return "Brings the character in front of you. With a second word (a rank number or another part of the name) it "
           "picks the n-th such character.";
}
