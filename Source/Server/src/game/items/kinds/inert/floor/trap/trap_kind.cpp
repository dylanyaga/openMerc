/*
 * TrapKind (game/items/kinds/inert/floor/trap/trap_kind.h).
 */
#include "core/server.h"
#include "game/items/items.h"
#include "game/items/kinds/inert/floor/trap/trap_kind.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game/items/item_data.h"
#include "core/helper.h"
#include "app/game.h"
#include "app/game_log.h"
#include "game/effects/effect_kind.h"
#include "game/skills/skill_driver.h"

static void trap1(Character cn, int in)
{
    int n;

    if ((n = TrapData(Item(in)).link())) {
        in = Tile(n)->it;
        if (!in || Item(in)->active || Item(in)->data[0]) {
            cn.log(0, "You stepped on a trap, but nothing happened!\n");
            return;
        }
    }

    n = RANDOM(12);
    in = cn->worn[n];

    if (in) {
        cn.log(0, "You triggered an acid attack. Your %s desintegrated.\n", Item(in)->name);
        chlog(cn.nr(), "Stepped on Acid Trap, %s (t=%d) vanished", Item(in)->name, Item(in)->temp);
        Item(in)->used = USE_EMPTY;
        cn->worn[n] = 0;
        cn.update();
    } else {
        cn.log(0, "You triggered an acid attack, but it hit only your skin.\n");
        chlog(cn.nr(), "Stepped on Acid Trap");
        cn.hurt(Character(), 350, 0);
    }
}

static void trap2(Character cn, int tmp)
{
    int cc;

    cc = Npc::spawn(tmp, 0).nr();
    if (!Character(cc).place_near(cn->x, cn->y)) {
        xlog("drop failed");
        Character(cc)->used = USE_EMPTY;
        return;
    }
    Character(cc).update();
    Character(cc)->attack_cn = cn.nr();
}

static void start_trap(Character cn, int in)
{
    if (Item(in)->duration) {
        Item(in)->active = Item(in)->duration;
        if (Item(in)->light[0] != Item(in)->light[1] && Item(in)->x > 0) {
            game().map.add_light(Item(in)->x, Item(in)->y, Item(in)->light[1] - Item(in)->light[0]);
        }
    }

    switch (TrapData(Item(in)).type()) {
    case 0:
        chlog(cn.nr(), "Stepped on Arrow Trap");
        cn.log(0, "You feel a sudden pain!\n");
        cn.hurt(Character(), 250, 0);
        break;

    case 1:
        chlog(cn.nr(), "Stepped on Attack Trigger Trap");
        cn.log(0, "You hear a loud croaking noise!\n");
        game().map.notice_hit_me(cn, Item(in)->x, Item(in)->y);
        break;

    case 2:
        trap1(cn, in);
        break;
    case 3:
        trap2(cn, 323);
        break;
    case 4:
        trap2(cn, 324);
        break;
    default:
        cn.log(0, "Phew. Must be your lucky day today.\n");
        break;
    }
}

int TrapKind::step(Character c, Item it) const
{
    if (c.is_player()) {
        start_trap(c, it.nr());
    } else {
        c.log(0, "You stepped on a trap. Fortunately, nothing happened.\n");
    }

    return 0;
}

void TrapKind::step_off(Character c, Item it) const
{
    if (it->active) {
        it->active = 0;
        if (it->light[0] != it->light[1] && it->x > 0) {
            game().map.add_light(it->x, it->y, it->light[0] - it->light[1]);
        }
    }
}
