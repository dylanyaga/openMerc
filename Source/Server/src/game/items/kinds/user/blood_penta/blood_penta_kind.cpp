/*
 * BloodPentaKind (game/items/kinds/user/blood_penta/blood_penta_kind.h).
 */
#include "core/server.h"
#include "game/items/items.h"
#include "game/items/kinds/user/blood_penta/blood_penta_kind.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game/items/item_data.h"
#include "app/game.h"
#include "app/game_log.h"
#include "core/helper.h"

int BloodPentaKind::use_by(Character c, Item it) const
{
    c.log(1, "You try to wipe off the blood, but it seems to be coming back slowly.\n");
    BloodPentagramData(it).set_state(1);
    it->sprite[0] = BloodPentagramData(it).sprite() + BloodPentagramData(it).state();

    return 1;
}

void BloodPentaKind::expire(Item it) const
{
    if (BloodPentagramData(it).state()) {
        BloodPentagramData(it).set_state(BloodPentagramData(it).state() + 1);
        if (BloodPentagramData(it).state() > 7) {
            BloodPentagramData(it).set_state(0);
        }
        it->sprite[0] = BloodPentagramData(it).sprite() + BloodPentagramData(it).state();
    }
}
