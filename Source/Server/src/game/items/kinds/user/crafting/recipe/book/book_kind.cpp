/*
 * BookKind (game/items/kinds/user/crafting/recipe/book/book_kind.h).
 */
#include "core/server.h"
#include "game/items/kinds/user/crafting/recipe/book/book_kind.h"
#include "app/game.h"

int BookKind::result(Character c, Item it, Item held) const
{
    return look_up(c, book(), it->temp, held->temp);
}

int BookKind::look_up(Character c, const RecipeBook &b, int base, int ingredient)
{
    const RecipeBook::Row *row = b.find(base, ingredient);
    const std::string &told = row ? row->refusal : b.miss;

    if (!told.empty()) {
        c.log(b.font, "%s", told.c_str());
    }
    return row ? row->result : 0;
}
