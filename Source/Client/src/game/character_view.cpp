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
#include "gfx/fx_bits.h"
#include "gfx/render.h"
#include "game/equipment.h"
#include "game/layout.h"
#include "game/panel_draw.h"
#include "game/mouse.h"
#include "app/client_root.h"

/* a line in the middle of the character's box */
static void centred(int y, const char *text)
{
    const ui_char_geo &cg = client().layout.cg;

    app().renderer->xputtext(PX(UI_CHAR, cg.text_x + (cg.text_w - 6 * (int)strlen(text)) / 2), PY(UI_CHAR, y), 1, "%s",
                             text);
}

/* what is worn, each thing in its place */
static void draw_worn(int n, int sprite, bool lit)
{
    const ui_rect r = ui_equip_rect(n);

    if (sprite) {
        app().renderer->icon(sprite, r.x, r.y, lit ? FX_LIT : 0);
    }
}

/* hitpoints (0), endurance (1) and mana (2): the most in dark grey, what there is over it in red, orange or purple;
   whole = the value that fills the bar to 100% (bar_full wide; twice that is the end of it) */
static void vital_bar(int i, int value, int most, int whole)
{
    static const color_t colours[3] = {rgb565(23, 4, 3), rgb565(23, 26, 0), rgb565(14, 6, 21)};
    const ui_char_geo &cg = client().layout.cg;
    const int widest = client().layout.panels[UI_CHAR].w - 2 * cg.bar_x;
    auto bar = [&](int v, color_t colour) {
        const int n = whole > 0 ? min(124, v * 62 / whole) : 0; /* (the original's scale: 62 = 100%) */

        /* solid, never wider than the box */
        app().renderer->fillrect(PX(UI_CHAR, cg.bar_x), PY(UI_CHAR, cg.bar_y + i * cg.bar_dy),
                                 min(n * cg.bar_full / 62, widest), cg.bar_h, colour);
    };

    bar(most, rgb565(6, 12, 6));
    bar(value, colours[i]);
}

/* who stands in the box: the portrait, the rank's insignia, the name and the rank */
static void draw_person(int sprite, int points, const char *name)
{
    const ui_char_geo &cg = client().layout.cg;
    const int rank = Ranks::rank_of(points);

    if (sprite) {
        app().renderer->icon(sprite, PX(UI_CHAR, cg.sprite_x), PY(UI_CHAR, cg.sprite_y), 0, cg.sprite_scale);
    }
    app().renderer->icon(picture(Picture::first_rank, min(20, rank)), PX(UI_CHAR, cg.rank_x),
                         PY(UI_CHAR, cg.rank_spr_y));
    centred(cg.name_y, name);
    centred(cg.rank_y, rank_name[rank]);
}

static void draw_own_character(void)
{
    const cplayer &pl = client().world.pl;
    const InputState &in = client().input;

    for (int n = 0; n < EQUIP_PLACES; n++) {
        const EquipPlace &place = equip_places[n];
        const ui_rect r = ui_equip_rect(n);

        draw_worn(n, pl.worn[place.worn], in.hightlight == HL_EQUIPMENT && in.hightlight_sub == place.worn);
        if (equip_blocked(place)) {
            app().renderer->icon(picture(Picture::blocked_place), r.x, r.y);
        }
    }
    centred(client().layout.cg.top_name_y,
            in.selected_char ? client().world.names.of(in.selected_char).c_str() : pl.name);
    vital_bar(0, pl.a_hp, pl.hp[ST_TOTAL], pl.hp[ST_TOTAL]);
    vital_bar(1, pl.a_end, pl.end[ST_TOTAL], pl.end[ST_TOTAL]);
    vital_bar(2, pl.a_mana, pl.mana[ST_TOTAL], pl.mana[ST_TOTAL]);
    if (!client().world.show_shop) {
        draw_person(client().world.map[(TILEX / 2) + (TILEY / 2) * MAPX].obj2, pl.points_tot, pl.name);
    }
}

/* the character looked at: his bars are measured by the player's own */
static void draw_looked_at(const look &who)
{
    const cplayer &pl = client().world.pl;

    for (int n = 0; n < EQUIP_PLACES; n++) {
        draw_worn(n, who.worn[equip_places[n].worn], false);
    }
    vital_bar(0, (int)who.a_hp, (int)who.hp, pl.hp[ST_TOTAL]);
    vital_bar(1, (int)who.a_end, (int)who.end, pl.end[ST_TOTAL]);
    vital_bar(2, (int)who.a_mana, (int)who.mana, pl.mana[ST_TOTAL]);
    draw_person(who.sprite, (int)who.points, who.name);
}

static void draw_character(void)
{
    if (client().world.show_look) {
        draw_looked_at(client().world.look);
    } else {
        draw_own_character();
    }
    if (client().world.show_shop) {
        const look &shop = client().world.shop;

        draw_person(shop.sprite, (int)shop.points, shop.name);
    }
}

const Panel character_panel = {UI_CHAR, mouse_worn, draw_character};
