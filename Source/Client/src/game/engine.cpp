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

    if (client().world.pl.skill[m1][0] == 0 && client().world.pl.skill[m2][0] != 0) {
        return 1;
    }
    if (client().world.pl.skill[m2][0] == 0 && client().world.pl.skill[m1][0] != 0) {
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
    if (v >= client().world.pl.attrib[n][2]) {
        return HIGH_VAL;
    }

    return v * v * v * client().world.pl.attrib[n][3] / 20;
}

int hp_needed(int v)
{
    if (v >= client().world.pl.hp[2]) {
        return HIGH_VAL;
    }

    return v * client().world.pl.hp[3];
}

int end_needed(int v)
{
    if (v >= client().world.pl.end[2]) {
        return HIGH_VAL;
    }

    return v * client().world.pl.end[3] / 2;
}

int mana_needed(int v)
{
    if (v >= client().world.pl.mana[2]) {
        return HIGH_VAL;
    }

    return v * client().world.pl.mana[3];
}

int skill_needed(int n, int v)
{
    if (v >= client().world.pl.skill[n][2]) {
        return HIGH_VAL;
    }

    return max(v, v * v * v * client().world.pl.skill[n][3] / 40);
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

int autohide(int x, int y)
{
    if (x >= (TILEX / 2) || (y <= TILEX / 2)) {
        return 0;
    }
    return 1;
}

int facing(int x, int y, int dir)
{
    if (dir == 1 && x == TILEX / 2 + 1 && y == TILEY / 2) {
        return 1;
    }
    if (dir == 2 && x == TILEX / 2 - 1 && y == TILEY / 2) {
        return 1;
    }
    if (dir == 4 && x == TILEX / 2 && y == TILEY / 2 + 1) {
        return 1;
    }
    if (dir == 3 && x == TILEX / 2 && y == TILEY / 2 - 1) {
        return 1;
    }

    return 0;
}

int mapxy_rand(int x, int y, int dur)
{
    int val, tim;

    val = (x * 43 + y * 77 + x * y + x * 17 + y * 39) % 666;
    tim = (client().world.ticker / dur) % 666;

    if (tim == val) {
        return client().world.ticker % dur;
    } else {
        return 0;
    }
}

void display_floortile(int tile, int light, int x, int y, int xoff, int yoff, int map_x, int map_y)
{
    switch (tile) {
    case 16980:
        tile += mapxy_rand(map_x, map_y, 10) / 2;
        break;
    }
    app().renderer->copysprite(tile, light, x, y, xoff, yoff);
}

void eng_display(int init) // optimize me!!!!!
{
    int x, y, m, tmp, selected_visible = 0, alpha, alphastr;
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

    if (client().layout.modern) {
        /* the skill list as long as the learned skills (sorted first) */
        int spells = 0;

        for (m = 0; m < UI_SKILLS && client().world.pl.skill[sorted_skill(m).nr][0]; m++) {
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

    if (client().layout.modern) { /* no frame hides the world's edges */
        app().renderer->fillrect(client().layout.world.x, client().layout.world.y, client().layout.world.w,
                                 client().layout.world.h, 0);
    }

    if (init) {
        if (client().settings.do_shadow) {
            app().renderer->shadow_clear();
        }
        client().screen.xoff = -client().world.map[(TILEX / 2) + (TILEY / 2) * MAPX].obj_xoff - 176; //-176;
        client().screen.yoff = -client().world.map[(TILEX / 2) + (TILEY / 2) * MAPX].obj_yoff;       //-176;

        mapx = client().world.map[(TILEX / 2) + (TILEY / 2) * MAPX].x;
        mapy = client().world.map[(TILEX / 2) + (TILEY / 2) * MAPX].y;

        for (y = TILEY - 1; y >= 0; y--) {
            for (x = 0; x < TILEX; x++) {
                // background
                m = x + y * MAPX;

                if (client().input.hightlight == HL_MAP && client().screen.tile_type == 0 &&
                    client().screen.tile_x == x && client().screen.tile_y == y) {
                    tmp = 16;
                } else {
                    tmp = 0;
                }
                if (client().world.map[m].flags & INVIS) {
                    tmp |= 64;
                }
                if (client().world.map[m].flags & INFRARED) {
                    tmp |= 256;
                }
                if (client().world.map[m].flags & UWATER) {
                    tmp |= 512;
                }

                display_floortile(client().world.map[m].back, client().world.map[m].light | tmp, x * 32, y * 32,
                                  client().screen.xoff, client().screen.yoff, client().world.map[x + y * MAPX].x,
                                  client().world.map[x + y * MAPX].y);

                if (client().world.map[m].x < 1024 && client().world.map[m].y < 1024 &&
                    !(client().world.map[m].flags & INVIS)) {
                    if (!client().world.xmap[client().world.map[m].y + client().world.map[m].x * 1024] ||
                        client().world.xmap[client().world.map[m].y + client().world.map[m].x * 1024] == 0xffff) {
                        client().world.xmap[client().world.map[m].y + client().world.map[m].x * 1024] =
                                (unsigned short)app().renderer->get_avgcol(client().world.map[m].back);
                    }
                }

                if (client().world.pl.goto_x == client().world.map[m].x &&
                    client().world.pl.goto_y == client().world.map[m].y) {
                    app().renderer->copysprite(31, 0, x * 32, y * 32, client().screen.xoff, client().screen.yoff);
                }
            }
        }

        for (y = TILEY - 1; y >= 0; y--) {
            for (x = 0; x < TILEX; x++) {
                m = x + y * MAPX;

                if (client().world.map[x + y * MAPX].flags & INVIS) {
                    continue; //tmp=128;
                } else {
                    tmp = 0;
                }

                if (client().world.map[m].flags & INFRARED) {
                    tmp |= 256;
                }
                if (client().world.map[m].flags & UWATER) {
                    tmp |= 512;
                }

                // object
                if (client().settings.pdata.hide == 0 || (client().world.map[m].flags & ISITEM) || autohide(x, y)) {
                    int tmp2;

                    if (client().world.map[m].obj1 > 16335 && client().world.map[m].obj1 < 16422 &&
                        client().world.map[m].obj1 != 16357 && client().world.map[m].obj1 != 16365 &&
                        client().world.map[m].obj1 != 16373 && client().world.map[m].obj1 != 16381 &&
                        client().world.map[m].obj1 != 16357 && client().world.map[m].obj1 != 16389 &&
                        client().world.map[m].obj1 != 16397 && client().world.map[m].obj1 != 16405 &&
                        client().world.map[m].obj1 != 16413 && client().world.map[m].obj1 != 16421 &&
                        !facing(x, y, client().world.pl.dir) && !autohide(x, y) &&
                        client().settings.pdata.hide) // mine hack

                    {
                        if (client().world.map[m].obj1 < 16358) {
                            tmp2 = 457;
                        } else if (client().world.map[m].obj1 < 16366) {
                            tmp2 = 456;
                        } else if (client().world.map[m].obj1 < 16374) {
                            tmp2 = 455;
                        } else if (client().world.map[m].obj1 < 16382) {
                            tmp2 = 466;
                        } else if (client().world.map[m].obj1 < 16390) {
                            tmp2 = 459;
                        } else if (client().world.map[m].obj1 < 16398) {
                            tmp2 = 458;
                        } else if (client().world.map[m].obj1 < 16398) {
                            tmp2 = 449;
                        } else if (client().world.map[m].obj1 < 16406) {
                            tmp2 = 468;
                        } else {
                            tmp2 = 467;
                        }

                        if (client().input.hightlight == HL_MAP && client().screen.tile_type == 1 &&
                            client().screen.tile_x == x && client().screen.tile_y == y) {
                            app().renderer->copysprite(tmp2, client().world.map[m].light | 16 | tmp, x * 32, y * 32,
                                                       client().screen.xoff, client().screen.yoff);
                        } else {
                            app().renderer->copysprite(tmp2, client().world.map[m].light | tmp, x * 32, y * 32,
                                                       client().screen.xoff, client().screen.yoff);
                        }
                    } else {
                        if (client().input.hightlight == HL_MAP && client().screen.tile_type == 1 &&
                            client().screen.tile_x == x && client().screen.tile_y == y) {
                            app().renderer->copysprite(client().world.map[m].obj1,
                                                       client().world.map[m].light | 16 | tmp, x * 32, y * 32,
                                                       client().screen.xoff, client().screen.yoff);
                        } else {
                            app().renderer->copysprite(client().world.map[m].obj1, client().world.map[m].light | tmp,
                                                       x * 32, y * 32, client().screen.xoff, client().screen.yoff);
                        }
                    }

                } else if (client().world.map[m].obj1) {
                    app().renderer->copysprite(client().world.map[m].obj1 + 1, client().world.map[m].light | tmp,
                                               x * 32, y * 32, client().screen.xoff, client().screen.yoff);
                }

                if (client().world.map[m].obj1 && client().world.map[m].x < 1024 && client().world.map[m].y < 1024) {
                    client().world.xmap[client().world.map[m].y + client().world.map[m].x * 1024] =
                            (unsigned short)app().renderer->get_avgcol(client().world.map[m].obj1);
                }

                // character
                if (client().screen.tile_type == 2 && client().screen.tile_x == x && client().screen.tile_y == y) {
                    tmp = 16;
                } else {
                    tmp = 0;
                }
                if (client().world.map[m].ch_nr == client().input.selected_char) {
                    tmp |= 32;
                    selected_visible = 1;
                }
                if (client().world.map[m].flags & INVIS) {
                    tmp |= 64;
                }
                if (client().world.map[m].flags & STONED) {
                    tmp |= 128;
                }
                if (client().world.map[m].flags & INFRARED) {
                    tmp |= 256;
                }
                if (client().world.map[m].flags & UWATER) {
                    tmp |= 512;
                }

                if (client().settings.do_shadow) {
                    app().renderer->shadow(client().world.map[m].obj2, x * 32, y * 32,
                                           client().screen.xoff + client().world.map[m].obj_xoff,
                                           client().screen.yoff + client().world.map[m].obj_yoff + 4);
                }
                app().renderer->copysprite(client().world.map[m].obj2, client().world.map[m].light | tmp, x * 32,
                                           y * 32, client().screen.xoff + client().world.map[m].obj_xoff,
                                           client().screen.yoff + client().world.map[m].obj_yoff);

                if (client().world.pl.attack_cn && client().world.pl.attack_cn == client().world.map[m].ch_nr) {
                    app().renderer->copysprite(34, 0, x * 32, y * 32,
                                               client().screen.xoff + client().world.map[m].obj_xoff,
                                               client().screen.yoff + client().world.map[m].obj_yoff);
                }

                if (client().world.pl.misc_action == DR_GIVE &&
                    client().world.pl.misc_target1 == client().world.map[m].ch_id) {
                    app().renderer->copysprite(45, 0, x * 32, y * 32,
                                               client().screen.xoff + client().world.map[m].obj_xoff,
                                               client().screen.yoff + client().world.map[m].obj_yoff);
                }

                if ((client().settings.pdata.show_names | client().settings.pdata.show_proz) &&
                    client().world.map[m].ch_nr) {
                    set_look_proz(client().world.map[m].ch_nr, client().world.map[m].ch_id,
                                  client().world.map[m].ch_proz);
                    app().renderer->gputtext(x * 32, y * 32, 1,
                                             lookup(client().world.map[m].ch_nr, client().world.map[m].ch_id),
                                             client().screen.xoff + client().world.map[m].obj_xoff,
                                             client().screen.yoff + client().world.map[m].obj_yoff);
                }

                if (client().world.pl.misc_action == DR_DROP &&
                    client().world.pl.misc_target1 == client().world.map[m].x &&
                    client().world.pl.misc_target2 == client().world.map[m].y) {
                    app().renderer->copysprite(32, 0, x * 32, y * 32, client().screen.xoff, client().screen.yoff);
                }
                if (client().world.pl.misc_action == DR_PICKUP &&
                    client().world.pl.misc_target1 == client().world.map[m].x &&
                    client().world.pl.misc_target2 == client().world.map[m].y) {
                    app().renderer->copysprite(33, 0, x * 32, y * 32, client().screen.xoff, client().screen.yoff);
                }
                if (client().world.pl.misc_action == DR_USE &&
                    client().world.pl.misc_target1 == client().world.map[m].x &&
                    client().world.pl.misc_target2 == client().world.map[m].y) {
                    app().renderer->copysprite(45, 0, x * 32, y * 32, client().screen.xoff, client().screen.yoff);
                }

                // effects
                if (client().world.map[m].flags2 & MF_MOVEBLOCK) {
                    app().renderer->copysprite(55, 0, x * 32, y * 32, client().screen.xoff, client().screen.yoff);
                }
                if (client().world.map[m].flags2 & MF_SIGHTBLOCK) {
                    app().renderer->copysprite(84, 0, x * 32, y * 32, client().screen.xoff, client().screen.yoff);
                }
                if (client().world.map[m].flags2 & MF_INDOORS) {
                    app().renderer->copysprite(56, 0, x * 32, y * 32, client().screen.xoff, client().screen.yoff);
                }
                if (client().world.map[m].flags2 & MF_UWATER) {
                    app().renderer->copysprite(75, 0, x * 32, y * 32, client().screen.xoff, client().screen.yoff);
                }
                //        if (map[m].flags2&MF_NOFIGHT) app().renderer->copysprite(58,0,x*32,y*32,xoff,yoff);
                if (client().world.map[m].flags2 & MF_NOMONST) {
                    app().renderer->copysprite(59, 0, x * 32, y * 32, client().screen.xoff, client().screen.yoff);
                }
                if (client().world.map[m].flags2 & MF_BANK) {
                    app().renderer->copysprite(60, 0, x * 32, y * 32, client().screen.xoff, client().screen.yoff);
                }
                if (client().world.map[m].flags2 & MF_TAVERN) {
                    app().renderer->copysprite(61, 0, x * 32, y * 32, client().screen.xoff, client().screen.yoff);
                }
                if (client().world.map[m].flags2 & MF_NOMAGIC) {
                    app().renderer->copysprite(62, 0, x * 32, y * 32, client().screen.xoff, client().screen.yoff);
                }
                if (client().world.map[m].flags2 & MF_DEATHTRAP) {
                    app().renderer->copysprite(73, 0, x * 32, y * 32, client().screen.xoff, client().screen.yoff);
                }
                if (client().world.map[m].flags2 & MF_NOLAG) {
                    app().renderer->copysprite(57, 0, x * 32, y * 32, client().screen.xoff, client().screen.yoff);
                }
                if (client().world.map[m].flags2 & MF_ARENA) {
                    app().renderer->copysprite(76, 0, x * 32, y * 32, client().screen.xoff, client().screen.yoff);
                }
                //        if (map[m].flags2&MF_TELEPORT2) app().renderer->copysprite(77,0,x*32,y*32,xoff,yoff);
                if (client().world.map[m].flags2 & MF_NOEXPIRE) {
                    app().renderer->copysprite(82, 0, x * 32, y * 32, client().screen.xoff, client().screen.yoff);
                }
                if (client().world.map[m].flags2 & 0x80000000) {
                    app().renderer->copysprite(72, 0, x * 32, y * 32, client().screen.xoff, client().screen.yoff);
                }

                if ((client().world.map[m].flags & (INJURED | INJURED1 | INJURED2)) == INJURED) {
                    app().renderer->copysprite(1079, 0, x * 32, y * 32,
                                               client().screen.xoff + client().world.map[m].obj_xoff,
                                               client().screen.yoff + client().world.map[m].obj_yoff);
                }
                if ((client().world.map[m].flags & (INJURED | INJURED1 | INJURED2)) == (INJURED | INJURED1)) {
                    app().renderer->copysprite(1080, 0, x * 32, y * 32,
                                               client().screen.xoff + client().world.map[m].obj_xoff,
                                               client().screen.yoff + client().world.map[m].obj_yoff);
                }
                if ((client().world.map[m].flags & (INJURED | INJURED1 | INJURED2)) == (INJURED | INJURED2)) {
                    app().renderer->copysprite(1081, 0, x * 32, y * 32,
                                               client().screen.xoff + client().world.map[m].obj_xoff,
                                               client().screen.yoff + client().world.map[m].obj_yoff);
                }
                if ((client().world.map[m].flags & (INJURED | INJURED1 | INJURED2)) ==
                    (INJURED | INJURED1 | INJURED2)) {
                    app().renderer->copysprite(1082, 0, x * 32, y * 32,
                                               client().screen.xoff + client().world.map[m].obj_xoff,
                                               client().screen.yoff + client().world.map[m].obj_yoff);
                }

                if (client().world.map[m].flags & DEATH) {
                    if (client().world.map[m].obj2) {
                        app().renderer->copysprite(280 + ((client().world.map[m].flags & DEATH) >> 17) - 1, 0, x * 32,
                                                   y * 32, client().screen.xoff + client().world.map[m].obj_xoff,
                                                   client().screen.yoff + client().world.map[m].obj_yoff);
                    } else {
                        app().renderer->copysprite(280 + ((client().world.map[m].flags & DEATH) >> 17) - 1, 0, x * 32,
                                                   y * 32, client().screen.xoff, client().screen.yoff);
                    }
                }
                if (client().world.map[m].flags & TOMB) {
                    app().renderer->copysprite(240 + ((client().world.map[m].flags & TOMB) >> 12) - 1,
                                               client().world.map[m].light, x * 32, y * 32, client().screen.xoff,
                                               client().screen.yoff);
                }

                alpha = 0;
                alphastr = 0;

                if (client().world.map[m].flags & EMAGIC) {
                    alpha |= 1;
                    alphastr = max((unsigned)alphastr, (client().world.map[m].flags & EMAGIC) >> 22);
                }

                if (client().world.map[m].flags & GMAGIC) {
                    alpha |= 2;
                    alphastr = max((unsigned)alphastr, (client().world.map[m].flags & GMAGIC) >> 25);
                }

                if (client().world.map[m].flags & CMAGIC) {
                    alpha |= 4;
                    alphastr = max((unsigned)alphastr, (client().world.map[m].flags & CMAGIC) >> 28);
                }
                if (alpha) {
                    app().renderer->alphaeffect_magic(alpha, alphastr, x * 32, y * 32,
                                                      client().screen.xoff + client().world.map[m].obj_xoff,
                                                      client().screen.yoff + client().world.map[m].obj_yoff);
                }
            }
        }
    } else {
        for (y = TILEY - 1; y >= 0; y--) {
            for (x = 0; x < TILEX; x++) {
                // background
                app().renderer->copysprite(SPR_EMPTY, 0, x * 32, y * 32, -176, 0);
            }
        }
    }

    if (!selected_visible) {
        client().input.selected_char = 0;
    }

    ui_draw_frame();

    if (init) {
        if (mapx < 1024 && mapy < 1024) { /* the middle tile's position comes from SV_SETORIGIN */
            client().world.xmap[mapy + mapx * 1024] = 0xffff;
        }

        if (client().layout.modern) { /* the map as the world is seen, filling its box */
            struct ui_rect &m = client().layout.panels[UI_MINIMAP];
            app().renderer->show_iso_map(client().world.xmap, mapx, mapy, m.x, m.y, m.w, m.h,
                                         client().layout.map_iso_zoom);
        }

        mapx -= 64;
        if (mapx < 0) {
            mapx = 0;
        }
        if (mapx > 1023 - 128) {
            mapx = 1023 - 128;
        }

        mapy = mapy - 64;
        if (mapy < 0) {
            mapy = 0;
        }
        if (mapy > 1023 - 128) {
            mapy = 1023 - 128;
        }

        if (!client().layout.modern) {
            app().renderer->show_map(client().world.xmap, mapy, mapx, client().layout.panels[UI_MINIMAP].x,
                                     client().layout.panels[UI_MINIMAP].y, client().layout.map_zoom);
        }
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
    layout_classic();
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
}

void cmd_exit(void)
{
    client().logout.request_exit();
}
