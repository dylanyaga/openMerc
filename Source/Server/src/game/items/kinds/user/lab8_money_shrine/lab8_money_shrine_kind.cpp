/*
 * Lab8MoneyShrineKind (game/items/kinds/user/lab8_money_shrine/lab8_money_shrine_kind.h).
 */
#include "core/server.h"
#include "game/items/items.h"
#include "game/items/kinds/user/lab8_money_shrine/lab8_money_shrine_kind.h"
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
int Lab8MoneyShrineKind::use_by(Character c, Item it) const
{
    // data[0] = minimum offering accepted
    // data[1] = teleport coordinate x
    // data[2] = teleport coordinate y

    int offer;
    if (c.hand().empty()) {
        c.log(1, "You get the feeling that it would be apropriate to give the Goddess a present.\n");
        return 0;
    }

    if (!c.hand().holds_money()) {
        c.log(1, "Only money is accepted at this shrine.\n");
        return 0;
    }

    offer = c.hand().money();
    if ((unsigned int)offer < MoneyShrineData(it).price()) {
        c.log(1, "Your offering is not sufficient, and was rejected.\n");
        return 0;
    }

    chlog(c.nr(), "offered %dG at %s", offer / 100, it->reference);

    c.hand().clear();
    c.transfer_to(MoneyShrineData(it).x(), MoneyShrineData(it).y());
    if (c->a_mana < to_milli(c->mana[ST_TOTAL])) {
        c->a_mana = to_milli(c->mana[ST_TOTAL]);
        c.log(0, "You feel the hand of the Goddess of Magic touch your mind.\n");
        c.show_effect(FX_GOODMAGIC);
    }
    return 1;
}
