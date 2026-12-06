/*
 * FloorPortalKind (game/items/kinds/inert/floor/floor_portal/floor_portal_kind.h).
 */
#include "core/server.h"
#include "game/items/items.h"
#include "game/items/kinds/inert/floor/floor_portal/floor_portal_kind.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game/items/item_data.h"
#include "core/helper.h"
#include "app/game.h"
#include "app/game_log.h"
#include "game/effects/effect_kind.h"
#include "game/skills/skill_driver.h"

/* CS, 991127: Teleport tile */
int FloorPortalKind::step(Character c, Item it) const
{
    int m, x, y, j, m2, m3;
    static int loc_off[] = {0, -MAPX, MAPX, 1, -1};

    if (c.nr() <= 0) {
        xlog("step_teleport(): cn = %d", c.nr());
        return -1;
    }
    x = TeleportData(it).x();
    y = TeleportData(it).y();
    if (!SANEXY(x, y)) {
        xlog("step_teleport(): bad coordinates in item %d", it.nr());
        return -1;
    }
    m = XY2M(x, y);
    m3 = 0;
    /* check for unoccupied landing spot */
    for (j = 0; j < (int)ARRAYSIZE(loc_off); j++) {
        m2 = m + loc_off[j];
        Tile t(m2);
        if (t->flags & MF_MOVEBLOCK) {
            continue;
        }
        if (t->ch) {
            continue;
        }
        if (t->to_ch) {
            continue;
        }
        if (t.item() && t.item().has(IF_MOVEBLOCK)) {
            continue;
        }
        if (t->flags & (MF_TAVERN | MF_DEATHTRAP)) {
            continue;
        }
        m3 = m2;
        break;
    }
    if (m3 == 0) {
        // target occupied: fail silently
        return -1;
    }
    c.show_effect(FX_GOODMAGIC);
    game().map.remove(c);

    /* mostly copied from game().map.place(Character()) */
    c->status = 0;
    c->attack_cn = 0;
    c->skill_nr = 0;
    c->goto_x = 0;

    // instead of game().map.place(Character(cn));
    Tile(m3)->ch = c.nr();
    Tile(m3)->to_ch = 0;
    c->x = m3 % MAPX;
    c->y = m3 / MAPX;
    game().map.notice_see(c);

    c.show_effect(FX_GOODMAGIC);
    return 2; // TELEPORT_SUCCESS
}
