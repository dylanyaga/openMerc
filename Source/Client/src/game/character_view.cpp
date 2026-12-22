/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "core/compat.h"
#include "app/app.h"
#include <stdio.h>
#include <string.h>
#include "core/common.h"
#include "Common/ranks.h"
#include "core/client.h"
#include "gfx/render.h"
#include "game/layout.h"
#include "game/panel_draw.h"
#include "game/mouse.h"
#include "app/client_root.h"

/* equipment slot n (in wntab order) */
#define WX(n) PX(UI_WORN, client().layout.cg.worn_x[(n) % 2])
#define WY(n) PY(UI_WORN, client().layout.cg.worn_y0 + ((n) / 2) * 35)

/* bar i (0 hitpoints, 1 endurance, 2 mana) of n pixels in the original's
   scale (62 = 100%, at most 124): dark grey for the maximum (the original's
   blue) and red, orange or purple for the current value,
   client().layout.cg.bar_full wide at 100% */
static void vital_bar(int i, int n, color_t col)
{
    static const color_t bar_col[3] = {rgb565(23, 4, 3), rgb565(23, 26, 0),
                                       rgb565(14, 6, 21)}; /* muted red, orange, purple */

    /* solid (render_showbar blends with what is below), never wider than
       the panel (a value above its maximum doubles the bar at most) */
    col = col == COL_BLUE ? rgb565(6, 12, 6) : bar_col[i];
    app().renderer->fillrect(
            PX(UI_CHAR, client().layout.cg.bar_x),
            PY(UI_CHAR, client().layout.cg.bar_y + i * client().layout.cg.bar_dy),
            min(n * client().layout.cg.bar_full / 62, client().layout.panels[UI_CHAR].w - 2 * client().layout.cg.bar_x),
            client().layout.cg.bar_h, col);
}

static void draw_character(void)
{
    int n;
    const char *tmp;
    static const int wntab[20] = {WN_HEAD,  WN_CLOAK, WN_BODY,  WN_ARMS, WN_NECK, WN_BELT, WN_RHAND,
                                  WN_LHAND, WN_RRING, WN_LRING, WN_LEGS, WN_FEET, 0,       0,
                                  0,        0,        0,        0,       0,       0};
    int plr_sprite = client().world.map[(TILEX / 2) + (TILEY / 2) * MAPX].obj2;
    if (!client().world.show_look) {
        for (n = 0; n < 12; n++) {
            if (client().world.pl.worn[wntab[n]]) {
                if (client().input.hightlight == HL_EQUIPMENT && client().input.hightlight_sub == wntab[n]) {
                    app().renderer->copyspritex(client().world.pl.worn[wntab[n]], WX(n), WY(n), 16);
                } else {
                    app().renderer->copyspritex(client().world.pl.worn[wntab[n]], WX(n), WY(n), 0);
                }
            }
            if (client().screen.inv_block[wntab[n]]) {
                app().renderer->copyspritex(4, WX(n), WY(n), 0);
            }
        }

        if (client().input.selected_char) {
            tmp = client().world.names.of(client().input.selected_char).c_str();
        } else {
            tmp = client().world.pl.name;
        }
        app().renderer->xputtext(
                PX(UI_CHAR, client().layout.cg.text_x + (client().layout.cg.text_w - strlen(tmp) * 6) / 2),
                PY(UI_CHAR, client().layout.cg.top_name_y), 1, "%s", tmp);

        if (client().world.pl.hp[ST_TOTAL] > 0) {
            n = min(124, client().world.pl.hp[ST_TOTAL] * 62 / client().world.pl.hp[ST_TOTAL]);
        } else {
            n = 0;
        }
        vital_bar(0, n, COL_BLUE);

        if (client().world.pl.hp[ST_TOTAL] > 0) {
            n = min(124, client().world.pl.a_hp * 62 / client().world.pl.hp[ST_TOTAL]);
        } else {
            n = 0;
        }
        vital_bar(0, n, COL_GREEN);

        if (client().world.pl.end[ST_TOTAL] > 0) {
            n = min(124, client().world.pl.end[ST_TOTAL] * 62 / client().world.pl.end[ST_TOTAL]);
        } else {
            n = 0;
        }
        vital_bar(1, n, COL_BLUE);
        if (client().world.pl.end[ST_TOTAL] > 0) {
            n = min(124, client().world.pl.a_end * 62 / client().world.pl.end[ST_TOTAL]);
        } else {
            n = 0;
        }
        vital_bar(1, n, COL_GREEN);

        if (client().world.pl.mana[ST_TOTAL] > 0) {
            n = min(124, client().world.pl.mana[ST_TOTAL] * 62 / client().world.pl.mana[ST_TOTAL]);
        } else {
            n = 0;
        }
        vital_bar(2, n, COL_BLUE);

        if (client().world.pl.mana[ST_TOTAL] > 0) {
            n = min(124, client().world.pl.a_mana * 62 / client().world.pl.mana[ST_TOTAL]);
        } else {
            n = 0;
        }
        vital_bar(2, n, COL_GREEN);

        if (!client().world.show_shop) {
            app().renderer->copyspritex(10 + min(20, Ranks::rank_of(client().world.pl.points_tot)),
                                        PX(UI_CHAR, client().layout.cg.rank_x),
                                        PY(UI_CHAR, client().layout.cg.rank_spr_y), 0);
            app().renderer->copyspritex_scaled(plr_sprite, PX(UI_CHAR, client().layout.cg.sprite_x),
                                               PY(UI_CHAR, client().layout.cg.sprite_y), 0,
                                               client().layout.cg.sprite_scale);
            app().renderer->xputtext(
                    PX(UI_CHAR, client().layout.cg.text_x +
                                        (client().layout.cg.text_w - strlen(client().world.pl.name) * 6) / 2),
                    PY(UI_CHAR, client().layout.cg.name_y), 1, "%s", client().world.pl.name);
            app().renderer->xputtext(
                    PX(UI_CHAR, client().layout.cg.text_x +
                                        (client().layout.cg.text_w -
                                         strlen(rank_name[Ranks::rank_of(client().world.pl.points_tot)]) * 6) /
                                                2),
                    PY(UI_CHAR, client().layout.cg.rank_y), 1, "%s",
                    rank_name[Ranks::rank_of(client().world.pl.points_tot)]);
        }

    } else {
        if (client().world.look.worn[WN_HEAD]) {
            app().renderer->copyspritex(client().world.look.worn[WN_HEAD], WX(0), WY(0), 0);
        }
        if (client().world.look.worn[WN_CLOAK]) {
            app().renderer->copyspritex(client().world.look.worn[WN_CLOAK], WX(1), WY(1), 0);
        }
        if (client().world.look.worn[WN_BODY]) {
            app().renderer->copyspritex(client().world.look.worn[WN_BODY], WX(2), WY(2), 0);
        }
        if (client().world.look.worn[WN_ARMS]) {
            app().renderer->copyspritex(client().world.look.worn[WN_ARMS], WX(3), WY(3), 0);
        }
        if (client().world.look.worn[WN_BELT]) {
            app().renderer->copyspritex(client().world.look.worn[WN_BELT], WX(5), WY(5), 0);
        }
        if (client().world.look.worn[WN_NECK]) {
            app().renderer->copyspritex(client().world.look.worn[WN_NECK], WX(4), WY(4), 0);
        }
        if (client().world.look.worn[WN_RHAND]) {
            app().renderer->copyspritex(client().world.look.worn[WN_RHAND], WX(6), WY(6), 0);
        }
        if (client().world.look.worn[WN_LHAND]) {
            app().renderer->copyspritex(client().world.look.worn[WN_LHAND], WX(7), WY(7), 0);
        }
        if (client().world.look.worn[WN_LEGS]) {
            app().renderer->copyspritex(client().world.look.worn[WN_RRING], WX(8), WY(8), 0);
        }
        if (client().world.look.worn[WN_FEET]) {
            app().renderer->copyspritex(client().world.look.worn[WN_LRING], WX(9), WY(9), 0);
        }
        if (client().world.look.worn[WN_LEGS]) {
            app().renderer->copyspritex(client().world.look.worn[WN_LEGS], WX(10), WY(10), 0);
        }
        if (client().world.look.worn[WN_FEET]) {
            app().renderer->copyspritex(client().world.look.worn[WN_FEET], WX(11), WY(11), 0);
        }

        if (client().world.look.sprite) {
            app().renderer->copyspritex_scaled(client().world.look.sprite, PX(UI_CHAR, client().layout.cg.sprite_x),
                                               PY(UI_CHAR, client().layout.cg.sprite_y), 0,
                                               client().layout.cg.sprite_scale);
        }

        app().renderer->xputtext(
                PX(UI_CHAR,
                   client().layout.cg.text_x + (client().layout.cg.text_w -
                                                strlen(rank_name[Ranks::rank_of(client().world.look.points)]) * 6) /
                                                       2),
                PY(UI_CHAR, client().layout.cg.rank_y), 1, "%s", rank_name[Ranks::rank_of(client().world.look.points)]);
        app().renderer->xputtext(
                PX(UI_CHAR,
                   client().layout.cg.text_x + (client().layout.cg.text_w - strlen(client().world.look.name) * 6) / 2),
                PY(UI_CHAR, client().layout.cg.name_y), 1, "%s", client().world.look.name);

        if (client().world.pl.hp[ST_TOTAL]) {
            n = min(124, client().world.look.hp * 62 / client().world.pl.hp[ST_TOTAL]);
        } else {
            n = 0;
        }
        vital_bar(0, n, COL_BLUE);

        if (client().world.pl.hp[ST_TOTAL]) {
            n = min(124, client().world.look.a_hp * 62 / client().world.pl.hp[ST_TOTAL]);
        } else {
            n = 0;
        }
        vital_bar(0, n, COL_RED);

        if (client().world.pl.end[ST_TOTAL]) {
            n = min(124, client().world.look.end * 62 / client().world.pl.end[ST_TOTAL]);
        } else {
            n = 0;
        }
        vital_bar(1, n, COL_BLUE);
        if (client().world.pl.end[ST_TOTAL]) {
            n = min(124, client().world.look.a_end * 62 / client().world.pl.end[ST_TOTAL]);
        } else {
            n = 0;
        }
        vital_bar(1, n, COL_RED);

        if (client().world.pl.mana[ST_TOTAL]) {
            n = min(124, client().world.look.mana * 62 / client().world.pl.mana[ST_TOTAL]);
        } else {
            n = 0;
        }
        vital_bar(2, n, COL_BLUE);
        if (client().world.pl.mana[ST_TOTAL]) {
            n = min(124, client().world.look.a_mana * 62 / client().world.pl.mana[ST_TOTAL]);
        } else {
            n = 0;
        }
        vital_bar(2, n, COL_RED);

        app().renderer->copyspritex(10 + min(20, Ranks::rank_of(client().world.look.points)),
                                    PX(UI_CHAR, client().layout.cg.rank_x), PY(UI_CHAR, client().layout.cg.rank_spr_y),
                                    0);
    }

    if (client().world.show_shop) {
        if (client().world.shop.sprite) {
            app().renderer->copyspritex_scaled(client().world.shop.sprite, PX(UI_CHAR, client().layout.cg.sprite_x),
                                               PY(UI_CHAR, client().layout.cg.sprite_y), 0,
                                               client().layout.cg.sprite_scale);
        }
        app().renderer->copyspritex(10 + min(20, Ranks::rank_of(client().world.shop.points)),
                                    PX(UI_CHAR, client().layout.cg.rank_x), PY(UI_CHAR, client().layout.cg.rank_spr_y),
                                    0);
        app().renderer->xputtext(
                PX(UI_CHAR,
                   client().layout.cg.text_x + (client().layout.cg.text_w -
                                                strlen(rank_name[Ranks::rank_of(client().world.shop.points)]) * 6) /
                                                       2),
                PY(UI_CHAR, client().layout.cg.rank_y), 1, "%s", rank_name[Ranks::rank_of(client().world.shop.points)]);
        app().renderer->xputtext(
                PX(UI_CHAR,
                   client().layout.cg.text_x + (client().layout.cg.text_w - strlen(client().world.shop.name) * 6) / 2),
                PY(UI_CHAR, client().layout.cg.name_y), 1, "%s", client().world.shop.name);
    }
}

const Panel character_panel = {UI_CHAR, mouse_worn, draw_character};
