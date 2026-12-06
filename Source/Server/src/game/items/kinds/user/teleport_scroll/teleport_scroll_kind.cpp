/*
 * TeleportScrollKind (game/items/kinds/user/teleport_scroll/teleport_scroll_kind.h).
 */
#include "core/server.h"
#include "game/items/items.h"
#include "game/items/kinds/user/teleport_scroll/teleport_scroll_kind.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game/items/item_data.h"
#include "app/game_log.h"
#include "core/helper.h"
#include "game/area.h"
#include "game/effects/effect_kind.h"
#include "game/god/god.h"
#include "game/skills/skill_driver.h"

int TeleportScrollKind::use_by(Character c, Item it) const
{
    chlog(c.nr(), "Used teleport scroll to %d,%d (%s)", TeleScrollData(it).x(), TeleScrollData(it).y(),
          get_area_m(TeleScrollData(it).x(), TeleScrollData(it).y(), 0));

    if (TeleScrollData(it).lagtime() && TeleScrollData(it).lagtime() + minutes(4) < (unsigned int)globals()->ticker) {
        chlog(c.nr(), "Lag Scroll Time Difference: %d ticks (%.2fs)", globals()->ticker - TeleScrollData(it).lagtime(),
              (globals()->ticker - TeleScrollData(it).lagtime()) / (double)TICKS);

        c.log(0, "Sorry, this lag scroll was too old. You need to use it four minutes after lagging out or earlier!\n");

        return 1;
    }

    Item recall = Item::create_or_log(IT_BLANK, "teleport2");
    if (!recall) {
        return 0;
    }

    copy_text(recall->name, "Teleport");
    recall->flags |= IF_SPELL;
    recall->sprite[1] = 90;
    recall->duration = recall->active = 180;
    recall->temp = SK_RECALL;
    recall->power = it->power;
    RecallData(recall).set_x(TeleScrollData(it).x());
    RecallData(recall).set_y(TeleScrollData(it).y());

    if (!c.add_spell(recall)) {
        c.log(1, "Magical interference neutralised the %s's effect.\n", recall->name);
        return 0;
    }
    c.show_effect(FX_CASTERMAGIC);

    return 1;
}
