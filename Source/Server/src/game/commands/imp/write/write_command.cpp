/*
 * WriteCommand (game/commands/imp/write/write_command.h).
 */
#include "core/server.h"
#include "game/commands/imp/write/write_command.h"
#include "app/game_log.h"
#include "core/helper.h"

namespace {

void do_create_note(Character cn, char *text)
{
    int m, tmp = IT_PARCHMENT; // empty parchment

    if (!text) {
        return; // we wont create 'note' if we havent any text
    }
    if (strlen(text) >= 199) {
        return; // we wont create it if text is larger
    }
    // than size of description (200)

    chlog(cn.nr(), "created note: %s.", text);

    for (m = 0; m < MAXINV; m++) // looking for free space in inventory
    {
        if (cn->item[m] == 0) {
            tmp = Item::create(tmp).nr(); // creating from the parchment template
            if (tmp)                      // successful
            {
                Item(tmp)->temp = 0;                      // clear template
                strcpy(&Item(tmp)->description[0], text); // copy new description
                Item(tmp)->flags |= IF_NOEXPIRE;
                Item(tmp)->carried = cn.nr(); // carried by <cn.nr()>
                cn->item[m] = tmp;            // item is in inventory
            }

            cn.update();
            return;
        }
    }
    // failed to find free space
    cn.log(0, "You failed to create a note. Inventory is full!\n");
    return;
}

} // namespace

void WriteCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    auto &args = a.args;
    do_create_note(Character(cn), args[0]);
}

const char *WriteCommand::args() const
{
    return "<text>";
}

const char *WriteCommand::summary() const
{
    return "write a scroll";
}

const char *WriteCommand::detail() const
{
    return "Puts a parchment with the text (under 199 characters) in your backpack.";
}
