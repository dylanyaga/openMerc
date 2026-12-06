/*
 * CraftingKind (game/items/kinds/user/crafting/crafting_kind.h).
 */
#include "core/server.h"
#include "game/items/kinds/user/crafting/crafting_kind.h"

int CraftingKind::use_by(Character c, Item it) const
{
    if (!c.sane() || !it.sane()) {
        return 0;
    }

    Item held = c.hand().item(); /* none for money in the hand */
    if (!held) {
        return alone(c, it);
    }
    if (!held.sane()) {
        return 0;
    }
    if (on_ground(c, it)) {
        return 0;
    }
    return craft(c, it, held);
}

int CraftingKind::alone(Character c, Item) const
{
    c.log(0, "What do you want to do with it?\n");
    return 0;
}

bool CraftingKind::on_ground(Character c, Item it)
{
    if (it->carried) {
        return false;
    }
    c.log(0, "Too difficult to do on the ground.\n");
    return true;
}
