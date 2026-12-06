/*
 * DeathMistKind's tick (game/effects/death_mist/death_mist_kind.h).
 */
#include <stdio.h>
#include <stdlib.h>
#include "core/server.h"
#include "game/items/item_data.h"
#include "core/helper.h"
#include "game/effects/death_mist/death_mist_kind.h"
#include "game/effect_ticker.h"
#include "app/game.h"
#include "app/game_log.h"

static int can_drop(int m)
{
    Tile t(m);
    if (t->ch || t->to_ch || t->it || t.has(MF_MOVEBLOCK) || t.has(MF_DEATHTRAP) || t->fsprite) {
        return 0;
    }
    return 1;
}

/* FX_DEATHMIST: death mist */
void DeathMistKind::tick(Effect fx) const
{
    int m, flag, z;

    fx->duration++;
    if (fx->duration == 19) {
        fx->used = 0;

        fx_tile(fx)->flags &= ~MF_GFX_DEATH;
    } else {
        m = fx_tile(fx).nr();
        Tile(m)->flags &= ~MF_GFX_DEATH;
        Tile(m)->flags |= ((unsigned long long)fx->duration) << 40;

        if (fx->duration == 9) {
            game().map.remove(Character(fx.data(FXD_CHAR)));

            if (can_drop(m)) {
                ;
            } else if (can_drop(m + 1)) {
                m += 1;
            } else if (can_drop(m - 1)) {
                m += -1;
            } else if (can_drop(m + MAPX)) {
                m += MAPX;
            } else if (can_drop(m - MAPX)) {
                m += -MAPX;
            } else if (can_drop(m + 1 + MAPX)) {
                m += 1 + MAPX;
            } else if (can_drop(m + 1 - MAPX)) {
                m += 1 - MAPX;
            } else if (can_drop(m - 1 + MAPX)) {
                m += -1 + MAPX;
            } else if (can_drop(m - 1 - MAPX)) {
                m += -1 - MAPX;
            } else if (can_drop(m + 2)) {
                m += 2;
            } else if (can_drop(m - 2)) {
                m += -2;
            } else if (can_drop(m + 2 * MAPX)) {
                m += 2 * MAPX;
            } else if (can_drop(m - 2 * MAPX)) {
                m += -2 * MAPX;
            } else if (can_drop(m + 2 + MAPX)) {
                m += 2 + MAPX;
            } else if (can_drop(m + 2 - MAPX)) {
                m += 2 - MAPX;
            } else if (can_drop(m - 2 + MAPX)) {
                m += -2 + MAPX;
            } else if (can_drop(m - 2 - MAPX)) {
                m += -2 - MAPX;
            } else if (can_drop(m + 1 + 2 * MAPX)) {
                m += 1 + 2 * MAPX;
            } else if (can_drop(m + 1 - 2 * MAPX)) {
                m += 1 - 2 * MAPX;
            } else if (can_drop(m - 1 + 2 * MAPX)) {
                m += -1 + 2 * MAPX;
            } else if (can_drop(m - 1 - 2 * MAPX)) {
                m += -1 - 2 * MAPX;
            } else if (can_drop(m + 2 + 2 * MAPX)) {
                m += 2 + 2 * MAPX;
            } else if (can_drop(m + 2 - 2 * MAPX)) {
                m += 2 - 2 * MAPX;
            } else if (can_drop(m - 2 + 2 * MAPX)) {
                m += -2 + 2 * MAPX;
            } else if (can_drop(m - 2 - 2 * MAPX)) {
                m += -2 - 2 * MAPX;
            } else {
                Character dead(fx.data(FXD_CHAR));
                CharTemplate temp = dead.tmpl();

                chlog(dead.nr(), "could not drop grave");

                dead.destroy_items();
                dead->used = USE_EMPTY;

                if (dead.has(CF_RESPAWN)) {
                    fx_add_effect(FX_RESPAWNTIMER, minutes(5) + RANDOM(minutes(10)), temp->x, temp->y, temp.nr());
                }
                m = 0;
            }

            if (m) {
                Character dead(fx.data(FXD_CHAR));

                flag = 0;
                for (z = 0; z < 40 && !flag; z++) {
                    if (dead->item[z]) {
                        flag = 1;
                        break;
                    }
                }
                for (z = 0; z < 20 && !flag; z++) {
                    if (dead->worn[z]) {
                        flag = 1;
                        break;
                    }
                }
                if (!dead.hand().empty()) {
                    flag = 1;
                }
                if (dead->gold) {
                    flag = 1;
                }

                if (flag) {
                    Tile(m)->flags |= MF_MOVEBLOCK;
                    Effect tomb(fx_add_effect(FX_TOMB, 0, m % MAPX, m / MAPX, fx.data(FXD_CHAR)));
                    tomb.set_data(FXD_KILLER, fx.data(FXD_KILLER));
                } else {
                    CharTemplate temp = dead.tmpl();

                    dead.destroy_items();
                    dead->used = USE_EMPTY;

                    if (temp.nr() && dead.has(CF_RESPAWN)) {
                        if (temp.nr() == CT_RATLINGKING || temp.nr() == CT_GREENLINGKING) {
                            fx_add_effect(FX_RESPAWNTIMER, minutes(20) + RANDOM(minutes(5)), temp->x, temp->y,
                                          temp.nr());
                        } else {
                            fx_add_effect(FX_RESPAWNTIMER, minutes(4) + RANDOM(minutes(1)), temp->x, temp->y,
                                          temp.nr());
                        }
                        xlog("respawn %d (%s): YES", dead.nr(), dead->name);
                    } else {
                        xlog("respawn %d (%s): NO", dead.nr(), dead->name);
                    }
                }
            }
        }
    }
}
