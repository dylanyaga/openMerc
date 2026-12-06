/*
 * RingPartKind (game/items/kinds/user/crafting/recipe/ring_part/ring_part_kind.h).
 */
#include "core/server.h"
#include "game/items/items.h"
#include "game/items/kinds/user/crafting/recipe/ring_part/ring_part_kind.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game/items/item_data.h"
#include "app/game_log.h"

int RingPartKind::use_by(Character c, Item it) const
{
    int t1, t2, r;

    if (it->carried == 0) {
        c.log(0, "Too difficult to do on the ground.\n");
        return 0;
    }

    t1 = it->temp;

    Item gem = c.held_item(); /* none for money in the hand (it was read as an item number: a crash) */
    if (!gem) {
        t2 = 0;
    } else {
        t2 = gem->temp;
    }

    if (t1 == IT_GOLD_PIECE && t2 == 0) {
        r = IT_GOLDEN_RING;
    } else if (t1 == IT_SILVER_PIECE && t2 == 0) {
        r = IT_SILVER_RING;
    } else if (t1 == IT_GOLDEN_RING) // plain golden ring
    {
        switch (t2) {
        case IT_SMALL_RUBY:
            r = IT_GOLDEN_SMALL_RUBY_RING;
            break; // small ruby
        case IT_MEDIUM_RUBY:
            r = IT_GOLDEN_MEDIUM_RUBY_RING;
            break; // med ruby
        case IT_BIG_RUBY:
            r = IT_GOLDEN_BIG_RUBY_RING;
            break; // big ruby
        case IT_SMALL_EMERALD:
            r = IT_GOLDEN_SMALL_EMERALD_RING;
            break; // small emerald
        case IT_MEDIUM_EMERALD:
            r = IT_GOLDEN_MEDIUM_EMERALD_RING;
            break; // med emerald
        case IT_BIG_EMERALD:
            r = IT_GOLDEN_BIG_EMERALD_RING;
            break; // big emerald
        case IT_SMALL_SAPPHIRE:
            r = IT_GOLDEN_SMALL_SAPPHIRE_RING;
            break; // small saphire
        case IT_MEDIUM_SAPPHIRE:
            r = IT_GOLDEN_MEDIUM_SAPPHIRE_RING;
            break; // med saphire
        case IT_BIG_SAPPHIRE:
            r = IT_GOLDEN_BIG_SAPPHIRE_RING;
            break; // big saphire
        case IT_HUGE_RUBY:
            r = IT_GOLDEN_HUGE_RUBY_RING;
            break; // huge ruby
        case IT_HUGE_EMERALD:
            r = IT_GOLDEN_HUGE_EMERALD_RING;
            break; // huge emerald
        case IT_HUGE_SAPPHIRE:
            r = IT_GOLDEN_HUGE_SAPPHIRE_RING;
            break; // huge saphire
        default:
            return 0;
        }
    } else if (t1 == IT_SILVER_RING) // plain silver ring
    {
        switch (t2) {
        case IT_SMALL_RUBY:
            r = IT_SILVER_SMALL_RUBY_RING;
            break; // small ruby
        case IT_MEDIUM_RUBY:
            r = IT_SILVER_MEDIUM_RUBY_RING;
            break; // med ruby
        case IT_BIG_RUBY:
            r = IT_SILVER_BIG_RUBY_RING;
            break; // big ruby
        case IT_SMALL_EMERALD:
            r = IT_SILVER_SMALL_EMERALD_RING;
            break; // small emerald
        case IT_MEDIUM_EMERALD:
            r = IT_SILVER_MEDIUM_EMERALD_RING;
            break; // med emerald
        case IT_BIG_EMERALD:
            r = IT_SILVER_BIG_EMERALD_RING;
            break; // big emerald
        case IT_SMALL_SAPPHIRE:
            r = IT_SILVER_SMALL_SAPPHIRE_RING;
            break; // small saphire
        case IT_MEDIUM_SAPPHIRE:
            r = IT_SILVER_MEDIUM_SAPPHIRE_RING;
            break; // med saphire
        case IT_BIG_SAPPHIRE:
            r = IT_SILVER_BIG_SAPPHIRE_RING;
            break; // big saphire
        case IT_HUGE_RUBY:
        case IT_HUGE_EMERALD:
        case IT_SIGN_CASTLEWAY:
            c.log(0, "This stone is too powerful for a silver ring.\n");
        default:
            return 0;
        }
    } else {
        return 0;
    }

    if (gem) {
        chlog(c.nr(), "Added %s to %s", gem->name, it->name);
    } else {
        chlog(c.nr(), "Polished %s", it->name);
    }

    if (gem) {
        c->citem = 0;
        gem->used = USE_EMPTY;
    }

    c.release(it);
    it->used = USE_EMPTY;

    Item made = Item::create(r);
    made->flags |= IF_UPDATE;
    c.take(made);

    return 1;
}
