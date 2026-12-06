/*
 * SkillScrollKind (game/items/kinds/raise_scroll/skill_scroll/skill_scroll_kind.h).
 */
#include "core/server.h"
#include "game/items/items.h"
#include "game/items/kinds/raise_scroll/skill_scroll/skill_scroll_kind.h"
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

bool SkillScrollKind::raise(Character c, Item it) const
{
    int nr, pts, v;

    nr = ScrollData(it).skill();

    if (c->skill[nr][ST_BARE]) {
        if (ScrollData(it).newonly()) {
            c.log(0, "You already know %s.\n", skilltab[nr].name);
            return false;
        }
        v = c->skill[nr][ST_BARE];
        if (v >= c->skill[nr][ST_MAX]) {
            c.log(0, "You cannot raise %s any higher.\n", skilltab[nr].name);
            return false;
        }
        c.log(1, "Raised %s by one.\n", skilltab[nr].name);
        chlog(c.nr(), "Used scroll to raise %s by one", skilltab[nr].name);
        pts = RaiseCost::skill(v, c->skill[nr][ST_DIFFICULTY]);
        c->points_tot += pts;
        c->skill[nr][ST_BARE]++;

        c.check_new_level();
    } else if (!c->skill[nr][ST_MAX]) {
        c.log(0, "This scroll teaches %s, which you cannot learn.\n", skilltab[nr].name);
        return false;
    } else {
        c->skill[nr][ST_BARE] = 1;
        c.log(1, "You learned %s!\n", skilltab[nr].name);
        chlog(c.nr(), "Used scroll to learn %s", skilltab[nr].name);
    }

    return true;
}
