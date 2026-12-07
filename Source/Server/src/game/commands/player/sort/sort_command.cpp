/*
 * SortCommand (game/commands/player/sort/sort_command.h).
 */
#include "core/server.h"
#include "game/commands/player/sort/sort_command.h"

void SortCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    auto &arg = a.arg;
    Character(cn).sort_inventory(arg[1]);
}

const char *SortCommand::args() const
{
    return "[<order>]";
}

const char *SortCommand::summary() const
{
    return "sort your backpack";
}

const char *SortCommand::detail() const
{
    return "Sorts your backpack by letters, the first counting most: w weapons, a armour, p potions and other items "
           "used up, h hit points, e endurance, m mana, v value. Ties go by value. Example: #sort wa.";
}
