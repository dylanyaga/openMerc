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

int RingPartKind::result(Character c, Item it, Item gem) const
{
    int t1 = it->temp, t2 = gem->temp, r;

    if (t1 == IT_GOLDEN_RING) // plain golden ring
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

    return r;
}

/* nothing (or money) in the hand: a piece of gold or silver turns into a
   plain ring */
int RingPartKind::alone(Character c, Item it) const
{
    int r;

    if (on_ground(c, it)) {
        return 0;
    }

    if (it->temp == IT_GOLD_PIECE) {
        r = IT_GOLDEN_RING;
    } else if (it->temp == IT_SILVER_PIECE) {
        r = IT_SILVER_RING;
    } else {
        return 0;
    }

    chlog(c.nr(), "Polished %s", it->name);
    make(c, it, Item(), r);

    return 1;
}
