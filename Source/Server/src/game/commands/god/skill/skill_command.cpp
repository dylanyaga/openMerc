/*
 * SkillCommand (game/commands/god/skill/skill_command.h).
 */
#include "core/server.h"
#include "game/commands/god/skill/skill_command.h"
#include "game/god/god.h"
#include "game/skills/skill_driver.h"

void SkillCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_skill(Character(cn), Character(Character(cn).char_from_arg(arg[1])), skill_lookup(arg[2]), atoi(arg[3]));
}

const char *SkillCommand::args() const
{
    return "<char> <skill> <value>";
}

const char *SkillCommand::summary() const
{
    return "set a skill";
}

const char *SkillCommand::detail() const
{
    return "Sets the character's skill (by name) to the value, 0 to 199.";
}
