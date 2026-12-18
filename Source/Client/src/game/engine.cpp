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
#pragma hdrstop
#include "platform/platform.h"
#include "gfx/render.h"
#include "core/common.h"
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

// from render.cpp

void do_msg(void);

const char *const at_name[5] = {"Braveness", "Willpower", "Intuition", "Agility", "Strength"};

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
   name (number 99 sorting last is the original's rule; no row has it) */
static int skill_cmp(const SkillRow *c, const SkillRow *d)
{
    int m1, m2;

    m1 = c->nr;
    m2 = d->nr;

    if (m1 == 99 && m2 != 99) {
        return 1;
    }
    if (m2 == 99 && m1 != 99) {
        return -1;
    }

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

// from main.cpp

// ************* CHARACTER ****************

const char *const rank[24] = {"Private",
                              "Private First Class",
                              "Lance Corporal",
                              "Corporal",
                              "Sergeant",
                              "Staff Sergeant",
                              "Master Sergeant",
                              "First Sergeant",
                              "Sergeant Major",
                              "Second Lieutenant",
                              "First Lieutenant",
                              "Captain",
                              "Major",
                              "Lieutenant Colonel",
                              "Colonel",
                              "Brigadier General",
                              "Major General",
                              "Lieutenant General",
                              "General",
                              "Field Marshal",
                              "Knight of openMerc",
                              "Baron of openMerc",
                              "Earl of openMerc",
                              "Warlord of openMerc"};

int points2rank(int v)
{
    if (v < 50) {
        return 0;
    }
    if (v < 850) {
        return 1;
    }
    if (v < 4900) {
        return 2;
    }
    if (v < 17700) {
        return 3;
    }
    if (v < 48950) {
        return 4;
    }
    if (v < 113750) {
        return 5;
    }
    if (v < 233800) {
        return 6;
    }
    if (v < 438600) {
        return 7;
    }
    if (v < 766650) {
        return 8;
    }
    if (v < 1266650) {
        return 9;
    }
    if (v < 1998700) {
        return 10;
    }
    if (v < 3035500) {
        return 11;
    }
    if (v < 4463550) {
        return 12;
    }
    if (v < 6384350) {
        return 13;
    }
    if (v < 8915600) {
        return 14;
    }
    if (v < 12192400) {
        return 15;
    }
    if (v < 16368450) {
        return 16;
    }
    if (v < 21617250) {
        return 17;
    }
    if (v < 28133300) {
        return 18;
    }
    if (v < 36133300) {
        return 19;
    }

    if (v < 49014500) {
        return 20;
    }
    if (v < 63000600) {
        return 21;
    }
    if (v < 80977100) {
        return 22;
    }

    return 23;
}

int attrib_needed(int n, int v)
{
    if (v >= client().world.pl.attrib[n][ST_MAX]) {
        return HIGH_VAL;
    }

    return v * v * v * client().world.pl.attrib[n][ST_DIFFICULTY] / 20;
}

int hp_needed(int v)
{
    if (v >= client().world.pl.hp[ST_MAX]) {
        return HIGH_VAL;
    }

    return v * client().world.pl.hp[ST_DIFFICULTY];
}

int end_needed(int v)
{
    if (v >= client().world.pl.end[ST_MAX]) {
        return HIGH_VAL;
    }

    return v * client().world.pl.end[ST_DIFFICULTY] / 2;
}

int mana_needed(int v)
{
    if (v >= client().world.pl.mana[ST_MAX]) {
        return HIGH_VAL;
    }

    return v * client().world.pl.mana[ST_DIFFICULTY];
}

int skill_needed(int n, int v)
{
    if (v >= client().world.pl.skill[n][ST_MAX]) {
        return HIGH_VAL;
    }

    return max(v, v * v * v * client().world.pl.skill[n][ST_DIFFICULTY] / 40);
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

/* a position inside a panel (game/layout.h) */

extern int inv_object; // object carried with the mouse cursor

#define LL client().layout.log_lines /* lines shown */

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

const char *lookup(int nr, unsigned short id)
{
    int n;

    if (nr >= client().world.lookmax) {
        client().world.looks = (struct looks *)realloc(client().world.looks, sizeof(struct looks) * (nr + 10));
        for (n = client().world.lookmax; n < nr + 10; n++) {
            strcpy(client().world.looks[n].name, "");
            client().world.looks[n].known = 0;
            client().world.looks[n].proz = 0;
        }
        client().world.lookmax = nr + 10;
    }

    if (id && id != client().world.looks[nr].id) {
        client().world.looks[nr].known = 0;
        client().world.looks[nr].name[0] = 0;
        client().world.looks[nr].proz = 0;
        client().world.looks[nr].id = id;
    }

    if (!client().world.looks[nr].known) {
        client().world.lookat = nr;
    }

    if (!id) {
        return client().world.looks[nr].name;
    }

    if (client().settings.pdata.show_names && client().settings.pdata.show_proz) {
        if (client().world.looks[nr].proz) {
            sprintf(client().screen.name_label, "%s %d%%", client().world.looks[nr].name,
                    client().world.looks[nr].proz);
            return client().screen.name_label;
        } else {
            return client().world.looks[nr].name;
        }
    } else if (client().settings.pdata.show_names) {
        return client().world.looks[nr].name;
    } else if (client().settings.pdata.show_proz) {
        if (client().world.looks[nr].proz) {
            sprintf(client().screen.name_label, "%d%%", client().world.looks[nr].proz);
            return client().screen.name_label;
        } else {
            return "";
        }
    } else {
        return "";
    }
}

void add_look(unsigned short nr, char *name, unsigned short id)
{
    int n;

    if (nr >= client().world.lookmax) {
        client().world.looks = (struct looks *)realloc(client().world.looks, sizeof(struct looks) * (nr + 10));
        for (n = client().world.lookmax; n < nr + 10; n++) {
            strcpy(client().world.looks[n].name, "");
            client().world.looks[n].known = 0;
            client().world.looks[n].proz = 0;
        }
        client().world.lookmax = nr + 10;
    }

    if (id != client().world.looks[nr].id) {
        client().world.looks[nr].known = 0;
        client().world.looks[nr].name[0] = 0;
        client().world.looks[nr].proz = 0;
    }

    strncpy(client().world.looks[nr].name, name, 16);
    client().world.looks[nr].name[16] = 0;
    client().world.looks[nr].known = 1;
    client().world.looks[nr].proz = 0;
    client().world.looks[nr].id = id;
}

void set_look_proz(unsigned short nr, unsigned short id, int proz)
{
    int n;

    if (nr >= client().world.lookmax) {
        client().world.looks = (struct looks *)realloc(client().world.looks, sizeof(struct looks) * (nr + 10));
        for (n = client().world.lookmax; n < nr + 10; n++) {
            strcpy(client().world.looks[n].name, "");
            client().world.looks[n].known = 0;
        }
        client().world.lookmax = nr + 10;
    }
    if (id != client().world.looks[nr].id) {
        client().world.looks[nr].known = 0;
        client().world.looks[nr].name[0] = 0;
        client().world.looks[nr].proz = 0;
        client().world.looks[nr].id = id;
    }
    client().world.looks[nr].proz = (unsigned char)proz;
}

void eng_display(int init) // optimize me!!!!!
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
        for (m = spells = 0; m < MAXSPELL; m++) {
            spells += client().world.pl.spell[m] != 0; /* active spells: their panel's rows move the right column */
        }
        ui_fit_spells(spells);
        if (client().screen.skill_pos > (unsigned)max(0, client().layout.skill_count - client().layout.skill_rows)) {
            client().screen.skill_pos = max(0, client().layout.skill_count - client().layout.skill_rows);
        }
    }

    /* no frame hides the world's edges */
    app().renderer->fillrect(client().layout.world.x, client().layout.world.y, client().layout.world.w,
                             client().layout.world.h, 0);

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

    ui_draw_frame();

    if (init) {
        if (mapx < 1024 && mapy < 1024) { /* the middle tile's position comes from the Origin message */
            client().world.xmap[mapy + mapx * 1024] = XMAP_PLAYER;
        }

        /* the map as the world is seen, filling its box */
        struct ui_rect &m = client().layout.panels[UI_MINIMAP];
        app().renderer->show_iso_map(client().world.xmap, mapx, mapy, m.x, m.y, m.w, m.h, client().layout.map_iso_zoom);
    }

    eng_display_win(init);
    if (init) {
        draw_overlays();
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

// DISPLAY: TEXT OUTPUT

/* one chat entry: the text as the server sent it (up to UI_LOG_WIDTH - 1
   characters); the lines are cut to the chat's width when drawn (log_wrap), so
   a resized window re-wraps the old text */
void tlog(char *text, char font)
{
    int n;
    if (!client().chat.log_ready) {
        // was a flattened loop over logtext[0][n] for n < XLL*width (out of bounds
        // of row 0 by the letter of C, so gcc may shorten it); same effect:
        memset(client().chat.logtext, 0, sizeof(client().chat.logtext));
        for (n = 0; n < XLL; n++) {
            client().chat.logfont[n] = 0;
        }
        client().chat.log_ready = 1;
    }

    if (strlen(text) < 1) {
        return;
    }

    do_msg();
    memmove(client().chat.logtext[1], client().chat.logtext[0], XLL * UI_LOG_WIDTH - UI_LOG_WIDTH);
    memmove(&client().chat.logfont[1], &client().chat.logfont[0], XLL - 1);
    memcpy(client().chat.logtext[0], text, min((size_t)UI_LOG_WIDTH - 1, strlen(text) + 1));
    client().chat.logfont[0] = font;
    client().chat.logtext[0][UI_LOG_WIDTH - 1] = 0;
}

void xlog(char font, const char *format, ...)
{
    va_list args;
    char buf[1024];

    va_start(args, format);
    vsprintf(buf, format, args);
    tlog(buf, font);
    va_end(args);
}

// ************* MAIN *********************

void init_engine(void)
{
    eng_init_map();
    eng_init_player();
}

void do_msg(void)
{
    app().platform->pump_events();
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

void engine_tick(void)
{
    client().world.ticker++;
    client().world.map.tick();
    client().world.fog.update(client().world.map, client().world.zones);
    client().world.clouds.update(client().world.map, client().world.zones);
    client().world.rain.update(client().world.map, client().world.zones);
    client().world.snow.update(client().world.map, client().world.zones);
    client().world.snowcover.update(client().world.map, client().world.zones);
    client().world.snow_depth.update(client().world.map, client().world.snowcover);
    client().world.puddles.update(client().world.map, client().world.zones);
}

void cmd_exit(void)
{
    client().logout.request_exit();
}
