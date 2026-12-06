/*
 * Lab8ShrineKind (game/items/kinds/user/lab8_shrine/lab8_shrine_kind.h).
 */
#include "core/server.h"
#include "game/items/items.h"
#include "game/items/kinds/user/lab8_shrine/lab8_shrine_kind.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game/items/item_data.h"
#include "core/helper.h"
#include "app/game_log.h"
#include "game/effects/effect_kind.h"
#include "game/god/god.h"
#include "game/items/item_ticker.h"

/* CS, 991127: Shrines in Lab 8 */
int Lab8ShrineKind::use_by(Character c, Item it) const
{
    // data[0] = item accepted as offering
    // data[1] = item returned as gift

    int offer, gift;
    if (c.hand().empty()) {
        c.log(1, "You get the feeling that it would be apropriate to give the Goddess a present.\n");
        return 0;
    }

    /* CS, 991130: Forgot to check for money here. <Slap Elrac> */
    if (!(offer = c.hand().item().nr()) || (Item(offer)->temp != Lab8ShrineData(it).offer())) {
        c.log(1, "The Goddess only wants her property back, and rejects your offer.\n");
        return 0;
    }

    c.hand().clear();
    Item(offer)->used = USE_EMPTY;

    chlog(c.nr(), "Offered %s at %s", Item(offer)->reference, it->reference);

    gift = Item::create(Lab8ShrineData(it).gift()).nr();
    if (!c.take(Item(gift))) {
        c.hand().hold(Item(gift));
        Item(gift)->carried = c.nr();
    }
    c.log(1, "The Goddess has given you a %s in return!\n", Item(gift)->reference);

    return 1;
}
