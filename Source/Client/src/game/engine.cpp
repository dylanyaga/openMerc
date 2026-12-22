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
#include <stdarg.h>
#include <stdlib.h>
#include <stdio.h>
#include <math.h>
#include <algorithm>
#include "platform/platform.h"
#include "gfx/render.h"
#include "core/common.h"
#include "Common/raise_cost.h"
#include "core/client.h"
#include "game/layout.h"
#include "game/purse.h"
#include "game/panel.h"
#include "game/draw_list.h"
#include "gfx/smooth.h"
#include "game/panel_draw.h"
#include "app/client_root.h"
#include "app/app.h"
#include "platform/sound.h"

const SkillRow &sorted_skill(int pos)
{
    return skill_table[client().screen.skill_order[pos]];
}

void reset_skill_order(void)
{
    for (int n = 0; n < MAXSKILL; n++) {
        client().screen.skill_order[n] = n;
    }
}

/* the skill list's order: the learned skills first, by sort key, then by
   name */
static int skill_cmp(const SkillRow *c, const SkillRow *d)
{
    int m1, m2;

    m1 = c->nr;
    m2 = d->nr;

    if (client().world.pl.skill[m1][ST_BARE] == 0 && client().world.pl.skill[m2][ST_BARE] != 0) {
        return 1;
    }
    if (client().world.pl.skill[m2][ST_BARE] == 0 && client().world.pl.skill[m1][ST_BARE] != 0) {
        return -1;
    }

    if (c->sortkey > d->sortkey) {
        return 1;
    }
    if (c->sortkey < d->sortkey) {
        return -1;
    }

    return strcmp(c->name, d->name);
}

/* sorts the list again (after a skill changed). Stable: rows that compare
   equal (only the unused ones, which the list never shows) keep their
   order; the qsort this replaces left theirs to the C library. */
void sort_skills(void)
{
    std::stable_sort(client().screen.skill_order, client().screen.skill_order + MAXSKILL,
                     [](int a, int b) { return skill_cmp(&skill_table[a], &skill_table[b]) < 0; });
}

// ************* CHARACTER ****************

int attrib_needed(int n, int v)
{
    const int *stat = client().world.pl.attrib[n];

    return v >= stat[ST_MAX] ? HIGH_VAL : RaiseCost::attrib(v, stat[ST_DIFFICULTY]);
}

int hp_needed(int v)
{
    const int *stat = client().world.pl.hp;

    return v >= stat[ST_MAX] ? HIGH_VAL : RaiseCost::hp(v, stat[ST_DIFFICULTY]);
}

int end_needed(int v)
{
    const int *stat = client().world.pl.end;

    return v >= stat[ST_MAX] ? HIGH_VAL : RaiseCost::end(v, stat[ST_DIFFICULTY]);
}

int mana_needed(int v)
{
    const int *stat = client().world.pl.mana;

    return v >= stat[ST_MAX] ? HIGH_VAL : RaiseCost::mana(v, stat[ST_DIFFICULTY]);
}

int skill_needed(int n, int v)
{
    const int *stat = client().world.pl.skill[n];

    return v >= stat[ST_MAX] ? HIGH_VAL : RaiseCost::skill(v, stat[ST_DIFFICULTY]);
}

// ************* MAP **********************

void eng_init_map(void)
{
    int n;

    client().world.map = (struct cmap *)calloc(MAPX * MAPY * sizeof(struct cmap), 1);

    for (n = 0; n < MAPX * MAPY; n++) {
        client().world.map[n].ba_sprite = SPR_EMPTY;
    }
}

void eng_init_player(void)
{
    memset(&client().world.pl, 0, sizeof(struct cplayer));
}

// ************* DISPLAY ******************

void eng_display_win(int init)
{
    if (init) {
        reset_block();
        if (client().world.show_shop) {
            client().world.show_look = 0;
        }
    }
    draw_panels(init);
}

void eng_display(int init)
{
    int m, selected_visible = 0;
    int mapx = 0, mapy = 0; /* set and used only when init */

    if (client().world.xm_flag) {
        for (m = 0; m < 1024 * 1024; m++) {
            client().world.xmap[m] = 0;
        }
        client().world.xm_flag = 0;
    }

    // check if we're visible. If not, just leave.
    if (!app().renderer->isvisible()) {
        return;
    }

    mouse(client().input.mx, client().input.my, 0);
    app().platform->set_cursor(client().input.cursor_type);
    client().item_tip.hover(init ? tip_target() : TipTarget(), app().platform->ticks_ms());

    // *******
    // * map *
    // *******

    {
        /* the skill list as long as the learned skills (sorted first) */
        int spells = 0;

        for (m = 0; m < UI_SKILLS && client().world.pl.skill[sorted_skill(m).nr][ST_BARE]; m++) {
            spells += sorted_skill(m).sortkey == 'R'; /* spells sort last among the learned */
        }
        ui_fit_skills(m, spells);
        if (client().screen.skill_pos > (unsigned)max(0, client().layout.skill_count - client().layout.skill_rows)) {
            client().screen.skill_pos = max(0, client().layout.skill_count - client().layout.skill_rows);
        }
    }

    /* the stone the world lies on, round the diamond of its tiles */
    ui_draw_background();

    if (init) {
        if (client().settings.do_shadow) {
            app().renderer->shadow_clear();
        }
        client().screen.xoff = -client().world.map[(TILEX / 2) + (TILEY / 2) * MAPX].obj_xoff - 176; //-176;
        client().screen.yoff = -client().world.map[(TILEX / 2) + (TILEY / 2) * MAPX].obj_yoff;       //-176;

        mapx = client().world.map[(TILEX / 2) + (TILEY / 2) * MAPX].x;
        mapy = client().world.map[(TILEX / 2) + (TILEY / 2) * MAPX].y;
    }

    gather_world(client().screen.draw_list, init, renderer_clips_view());
    if (init && client().screen.interp_f < 1.0f) {
        client().interp.apply(client().screen.draw_list, client().screen.interp_f);
    }
    submit_draw_list(client().screen.draw_list, *app().renderer);
    apply_map_colours(client().screen.draw_list, *app().renderer);
    selected_visible = client().screen.draw_list.selected_visible;

    if (!selected_visible) {
        client().input.selected_char = 0;
    }

    if (init) {
        if (mapx < 1024 && mapy < 1024) { /* the middle tile's position comes from the Origin message */
            client().world.xmap[mapy + mapx * 1024] = XMAP_PLAYER;
        }
    }

    eng_display_win(init);
    if (init) {
        draw_overlays();
        draw_item_tip();
    }

    // ********************
    // display cursors etc.
    // ********************

    if (init && client().world.pl.citem) {
        if (client().input.cursor_type == CT_DROP || client().input.cursor_type == CT_SWAP ||
            client().input.cursor_type == CT_USE) {
            app().renderer->copyspritex(client().world.pl.citem, client().input.mouse_x - 16,
                                        client().input.mouse_y - 16, 16);
        } else {
            app().renderer->copyspritex(client().world.pl.citem, client().input.mouse_x - 16,
                                        client().input.mouse_y - 16, 0);
        }
    }
}

// ************* MAIN *********************

void init_engine(void)
{
    eng_init_map();
    eng_init_player();
}

void eng_flip(unsigned int t)
{
    int diff;
    diff = t - app().platform->ticks_ms();
    if (diff > 0) {
        client().frames.idle += diff;
    }

    do {
        if (!app().platform->pump_events()) {
            app().platform->sleep(1);
        }
    } while (t > app().platform->ticks_ms());

    app().renderer->flip();

    client().frames.frame++;
}

void cmd_exit(void)
{
    client().logout.request_exit();
}
