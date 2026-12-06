/*
 * RecipeKind (game/items/kinds/user/crafting/recipe/recipe_kind.h).
 */
#include "core/server.h"
#include "game/items/kinds/user/crafting/recipe/recipe_kind.h"
#include "app/game_log.h"

int RecipeKind::craft(Character c, Item it, Item held) const
{
    int r = result(c, it, held);
    if (!r) {
        return 0;
    }

    chlog(c.nr(), "Added %s to %s", held->name, it->name);
    make(c, it, held, r);

    return 1;
}

void RecipeKind::make(Character c, Item it, Item held, int r)
{
    if (held) {
        held->used = USE_EMPTY;
        c.hand().clear();
    }

    c.release(it);
    it->used = USE_EMPTY;

    Item made = Item::create(r);
    made->flags |= IF_UPDATE;
    c.take(made);
}
