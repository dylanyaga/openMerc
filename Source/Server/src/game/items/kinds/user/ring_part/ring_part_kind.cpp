/*
 * RingPartKind (game/items/kinds/user/ring_part/ring_part_kind.h).
 */
#include "core/server.h"
#include "game/items/items.h"
#include "game/items/kinds/user/ring_part/ring_part_kind.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game/items/item_data.h"
#include "app/game_log.h"

int RingPartKind::use_by(Character c, Item it) const
{
    int t1, t2, r;

    t1 = it->temp;

    Item gem = c.held_item(); /* none for money in the hand (it was read as an item number: a crash) */
    if (!gem) {
        t2 = 0;
    } else {
        t2 = gem->temp;
    }

    if (t1 == 360 && t2 == 0) {
        r = 337;
    } else if (t1 == 361 && t2 == 0) {
        r = 338;
    } else if (t1 == 337) // plain golden ring
    {
        switch (t2) {
        case 339:
            r = 362;
            break; // small ruby
        case 340:
            r = 363;
            break; // med ruby
        case 341:
            r = 364;
            break; // big ruby
        case 342:
            r = 365;
            break; // small emerald
        case 343:
            r = 366;
            break; // med emerald
        case 344:
            r = 367;
            break; // big emerald
        case 345:
            r = 368;
            break; // small saphire
        case 346:
            r = 369;
            break; // med saphire
        case 347:
            r = 370;
            break; // big saphire
        case 487:
            r = 490;
            break; // huge ruby
        case 488:
            r = 491;
            break; // huge emerald
        case 489:
            r = 492;
            break; // huge saphire
        default:
            return 0;
        }
    } else if (t1 == 338) // plain silver ring
    {
        switch (t2) {
        case 339:
            r = 348;
            break; // small ruby
        case 340:
            r = 349;
            break; // med ruby
        case 341:
            r = 350;
            break; // big ruby
        case 342:
            r = 351;
            break; // small emerald
        case 343:
            r = 352;
            break; // med emerald
        case 344:
            r = 353;
            break; // big emerald
        case 345:
            r = 354;
            break; // small saphire
        case 346:
            r = 355;
            break; // med saphire
        case 347:
            r = 356;
            break; // big saphire
        case 487:
        case 488:
        case 499:
            c.log(0, "This stone is too powerful for a silver ring.\n");
        default:
            return 0;
        }
    } else {
        return 0;
    }

    Item made = Item::create(r);
    made->flags |= IF_UPDATE;

    if (gem) {
        c->citem = 0;
        gem->used = USE_EMPTY;
    }

    c.release(it);
    it->used = USE_EMPTY;

    c.take(made);

    return 1;
}
