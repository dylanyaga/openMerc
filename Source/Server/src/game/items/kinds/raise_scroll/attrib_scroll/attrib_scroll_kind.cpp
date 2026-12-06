/*
 * AttribScrollKind (game/items/kinds/raise_scroll/attrib_scroll/attrib_scroll_kind.h).
 */
#include "core/server.h"
#include "game/items/items.h"
#include "game/items/kinds/raise_scroll/attrib_scroll/attrib_scroll_kind.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game/skills/spell/spell.h"
#include "game/items/item_data.h"
#include "game/skills/ability.h"
#include "core/raise_cost.h"
#include "app/game_log.h"
#include "game/skills/skill_driver.h"
#include "game/stat.h"

bool AttribScrollKind::raise(Character c, Item it) const
{
    int nr, pts, v;

    nr = ScrollData(it).attrib();

    v = c->attrib[nr][ST_BARE];
    if (v >= c->attrib[nr][ST_MAX]) {
        c.log(0, "You cannot raise %s any higher.\n", at_name[nr]);
        return false;
    }
    c.log(1, "Raised %s by one.\n", at_name[nr]);
    chlog(c.nr(), "Used scroll to raise %s by one", at_name[nr]);

    pts = RaiseCost::attrib(v, c->attrib[nr][ST_DIFFICULTY]);
    c->points_tot += pts;
    c->attrib[nr][ST_BARE]++;

    c.check_new_level();

    return true;
}
