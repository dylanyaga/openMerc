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
#include "game/panels.h"
#include "app/client_root.h"
#include "app/app.h"
#include "platform/sound.h"

// from render.cpp

const char *lookup(int nr, unsigned short id);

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

static const char *const rank[24] = {"Private",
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
#define PX(p, dx) (client().layout.panels[p].x + (dx))
#define PY(p, dy) (client().layout.panels[p].y + (dy))

/* equipment slot n (in wntab order) */
#define WX(n) PX(UI_WORN, client().layout.cg.worn_x[(n) % 2])
#define WY(n) PY(UI_WORN, client().layout.cg.worn_y0 + ((n) / 2) * 35)

/* bar i (0 hitpoints, 1 endurance, 2 mana) of n pixels in the classic
   scale (62 = 100%, at most 124): the classic blue (the maximum) and green
   or red (the current value) bars, or the modern ones: dark grey and red,
   orange, purple, client().layout.cg.bar_full wide at 100% */
static void vital_bar(int i, int n, unsigned short col)
{
    static const unsigned short modern_col[3] = {(23 << 11) | (4 << 5) | 3, (23 << 11) | (26 << 5) | 0,
                                                 (14 << 11) | (6 << 5) | 21}; /* muted red, orange, purple */

    if (!client().layout.modern) {
        app().renderer->showbar(PX(UI_CHAR, client().layout.cg.bar_x),
                                PY(UI_CHAR, client().layout.cg.bar_y + i * client().layout.cg.bar_dy), n,
                                client().layout.cg.bar_h, col);
        return;
    }
    /* solid (render_showbar blends with what is below), never wider than
       the panel (a value above its maximum doubles the bar at most) */
    col = col == (unsigned short)BLUE ? (unsigned short)((6 << 11) | (12 << 5) | 6) : modern_col[i];
    app().renderer->fillrect(
            PX(UI_CHAR, client().layout.cg.bar_x),
            PY(UI_CHAR, client().layout.cg.bar_y + i * client().layout.cg.bar_dy),
            min(n * client().layout.cg.bar_full / 62, client().layout.panels[UI_CHAR].w - 2 * client().layout.cg.bar_x),
            client().layout.cg.bar_h, col);
}

extern int inv_object; // object carried with the mouse cursor

#define XS client().layout.log_cols  /* wrap chat lines here (layout.h) */
#define LL client().layout.log_lines /* lines shown */

#define MAXTS 20

void eng_display_win(int plr_sprite, int init)
{
    int y, n, m;
    const char *tmp;
    char buf[UI_LOG_WIDTH];
    static const int wntab[20] = {WN_HEAD,  WN_CLOAK, WN_BODY,  WN_ARMS, WN_NECK, WN_BELT, WN_RHAND,
                                  WN_LHAND, WN_RRING, WN_LRING, WN_LEGS, WN_FEET, 0,       0,
                                  0,        0,        0,        0,       0,       0};

    if (client().world.load) {
        app().renderer->xputtext(PX(UI_INFO, 28), PY(UI_INFO, 60 + MAXTS), 1, "%3d%%", client().world.load);
    }

    if (init) {
        reset_block();

        if (client().world.pl.mode == 2) {
            app().renderer->showbox(PX(UI_BUTTONS, 4), PY(UI_BUTTONS, 54), 45, 12, (unsigned short)(RED));
        } else if (client().world.pl.mode == 1) {
            app().renderer->showbox(PX(UI_BUTTONS, 52), PY(UI_BUTTONS, 54), 45, 12, (unsigned short)(RED));
        } else if (client().world.pl.mode == 0) {
            app().renderer->showbox(PX(UI_BUTTONS, 100), PY(UI_BUTTONS, 54), 45, 12, (unsigned short)(RED));
        }
        if (client().settings.pdata.show_proz) {
            app().renderer->showbox(PX(UI_BUTTONS, 149), PY(UI_BUTTONS, 54), 45, 12, (unsigned short)(RED));
        }
        if (client().settings.pdata.show_names) {
            app().renderer->showbox(PX(UI_BUTTONS, 100), PY(UI_BUTTONS, 69), 45, 12, (unsigned short)(RED));
        }
        if (client().settings.pdata.hide) {
            app().renderer->showbox(PX(UI_BUTTONS, 52), PY(UI_BUTTONS, 69), 45, 12, (unsigned short)(RED));
        }

        // inventory
        for (n = 0; n < client().layout.inv_cols * client().layout.inv_rows; n++) {
            if (client().world.pl.item[n + client().screen.inv_pos]) {
                if (client().input.hightlight == HL_BACKPACK &&
                    client().input.hightlight_sub == n + (signed)client().screen.inv_pos) {
                    app().renderer->copyspritex(client().world.pl.item[n + client().screen.inv_pos],
                                                PX(UI_INV, 1 + (n % client().layout.inv_cols) * 35),
                                                PY(UI_INV, 2 + (n / client().layout.inv_cols) * 35), 16);
                } else {
                    app().renderer->copyspritex(client().world.pl.item[n + client().screen.inv_pos],
                                                PX(UI_INV, 1 + (n % client().layout.inv_cols) * 35),
                                                PY(UI_INV, 2 + (n / client().layout.inv_cols) * 35), 0);
                }
            }
        }

        // spells (the modern layout has a panel of its own: panels.cpp)
        for (n = 0; n < MAXSPELL && !client().layout.modern; n++) {
            if (client().world.pl.spell[n]) {
                app().renderer->copyspritex(client().world.pl.spell[n], PX(UI_CHAR, 2 + (n % 5) * 24),
                                            PY(UI_CHAR, 4 + (n / 5) * 24), 15 - min(15, client().world.pl.active[n]));
            }
        }

        // scroll bar positions (only where not everything fits)
        if (client().layout.skill_rows < client().layout.skill_count) {
            app().renderer->showbar(
                    PX(UI_STATS, 207 + client().layout.stat_wide),
                    PY(UI_STATS, ui_row_top(8) + 35 +
                                         (client().screen.skill_pos * (client().layout.skill_rows * 14 - 82)) /
                                                 (client().layout.skill_count - client().layout.skill_rows)),
                    11, 11, (unsigned short)GREEN);
        }
        if (client().layout.inv_cols * client().layout.inv_rows < UI_INV_SLOTS) {
            app().renderer->showbar(
                    PX(UI_INV, client().layout.inv_cols * 35 + 1),
                    PY(UI_INV, 36 + (client().screen.inv_pos * (client().layout.inv_rows * 35 - 81)) /
                                               (UI_INV_SLOTS - client().layout.inv_cols * client().layout.inv_rows)),
                    11, 11, (unsigned short)GREEN);
        }

        // display info-texts
        app().renderer->xputtext(PX(UI_VITALS, 5), PY(UI_VITALS, 4), 1, "Hitpoints         %3d %3d",
                                 client().world.pl.a_hp, client().world.pl.hp[5]);
        app().renderer->xputtext(PX(UI_VITALS, 5), PY(UI_VITALS, 18), 1, "Endurance         %3d %3d",
                                 client().world.pl.a_end, client().world.pl.end[5]);
        app().renderer->xputtext(PX(UI_VITALS, 5), PY(UI_VITALS, 32), 1, "Mana              %3d %3d",
                                 client().world.pl.a_mana, client().world.pl.mana[5]);

        if (!client().layout.modern) { /* the purse shows it in the modern layout */
            app().renderer->xputtext(PX(UI_CHAR, 3), PY(UI_CHAR, 190), 1, "Money  %8dG %2dS",
                                     client().world.pl.gold / 100, client().world.pl.gold % 100);
        }
        app().renderer->xputtext(PX(UI_STATS, 117), PY(UI_STATS, ui_row_top(8 + client().layout.skill_rows) + 2), 1,
                                 "Update");
        app().renderer->xputtext(PX(UI_STATS, 162 + client().layout.stat_wide),
                                 PY(UI_STATS, ui_row_top(8 + client().layout.skill_rows) + 2), 1, "%7d",
                                 client().world.pl.points - client().screen.stat_points_used);

        app().renderer->xputtext(PX(UI_INFO, 4), PY(UI_INFO, 3), 1, "Weapon value   %10d", client().world.pl.weapon);
        app().renderer->xputtext(PX(UI_INFO, 4), PY(UI_INFO, 17), 1, "Armor value    %10d", client().world.pl.armor);
        app().renderer->xputtext(PX(UI_INFO, 4), PY(UI_INFO, 31), 1, "Experience     %10d",
                                 client().world.pl.points_tot);

        // display buttons
        for (n = 0; n < 12; n++) {
            app().renderer->xputtext(PX(UI_BUTTONS, 6 + (n % 4) * 49), PY(UI_BUTTONS, 8 + (n / 4) * 15), 1, "%s",
                                     client().settings.pdata.xbutton[n].name);
        }

        for (n = 0; n < MAXATTRIB; n++) {
            app().renderer->xputtext(PX(UI_STATS, 5), PY(UI_STATS, 4 + n * 14), 1, "%-16.16s  %3d", at_name[n],
                                     client().world.pl.attrib[n][5] + client().screen.stat_raised[n]);
            if (attrib_needed(n, client().world.pl.attrib[n][0] + client().screen.stat_raised[n]) <=
                client().world.pl.points - client().screen.stat_points_used) {
                app().renderer->put_char(PX(UI_STATS, 136), PY(UI_STATS, 4 + n * 14), 1, '+');
            }
            if (client().screen.stat_raised[n] > 0) {
                app().renderer->put_char(PX(UI_STATS, 150), PY(UI_STATS, 4 + n * 14), 1, '-');
            }
            if (attrib_needed(n, client().world.pl.attrib[n][0] + client().screen.stat_raised[n]) != HIGH_VAL) {
                app().renderer->xputtext(
                        PX(UI_STATS, 162 + client().layout.stat_wide), PY(UI_STATS, 4 + n * 14), 1, "%7d",
                        attrib_needed(n, client().world.pl.attrib[n][0] + client().screen.stat_raised[n]));
            }
        }

        app().renderer->xputtext(PX(UI_STATS, 5), PY(UI_STATS, 74), 1, "Hitpoints         %3d",
                                 client().world.pl.hp[5] + client().screen.stat_raised[5]);
        if (hp_needed(client().world.pl.hp[0] + client().screen.stat_raised[5]) <=
            client().world.pl.points - client().screen.stat_points_used) {
            app().renderer->put_char(PX(UI_STATS, 136), PY(UI_STATS, 74), 1, '+');
        }
        if (client().screen.stat_raised[5] > 0) {
            app().renderer->put_char(PX(UI_STATS, 150), PY(UI_STATS, 74), 1, '-');
        }
        if (hp_needed(client().world.pl.hp[0] + client().screen.stat_raised[5]) != HIGH_VAL) {
            app().renderer->xputtext(PX(UI_STATS, 162 + client().layout.stat_wide), PY(UI_STATS, 74), 1, "%7d",
                                     hp_needed(client().world.pl.hp[0] + client().screen.stat_raised[5]));
        }

        app().renderer->xputtext(PX(UI_STATS, 5), PY(UI_STATS, 88), 1, "Endurance         %3d",
                                 client().world.pl.end[5] + client().screen.stat_raised[6]);
        if (end_needed(client().world.pl.end[0] + client().screen.stat_raised[6]) <=
            client().world.pl.points - client().screen.stat_points_used) {
            app().renderer->put_char(PX(UI_STATS, 136), PY(UI_STATS, 88), 1, '+');
        }
        if (client().screen.stat_raised[6] > 0) {
            app().renderer->put_char(PX(UI_STATS, 150), PY(UI_STATS, 88), 1, '-');
        }
        if (end_needed(client().world.pl.end[0] + client().screen.stat_raised[6]) != HIGH_VAL) {
            app().renderer->xputtext(PX(UI_STATS, 162 + client().layout.stat_wide), PY(UI_STATS, 88), 1, "%7d",
                                     end_needed(client().world.pl.end[0] + client().screen.stat_raised[6]));
        }

        app().renderer->xputtext(PX(UI_STATS, 5), PY(UI_STATS, 102), 1, "Mana              %3d",
                                 client().world.pl.mana[5] + client().screen.stat_raised[7]);
        if (mana_needed(client().world.pl.mana[0] + client().screen.stat_raised[7]) <=
            client().world.pl.points - client().screen.stat_points_used) {
            app().renderer->put_char(PX(UI_STATS, 136), PY(UI_STATS, 102), 1, '+');
        }
        if (client().screen.stat_raised[7] > 0) {
            app().renderer->put_char(PX(UI_STATS, 150), PY(UI_STATS, 102), 1, '-');
        }
        if (mana_needed(client().world.pl.mana[0] + client().screen.stat_raised[7]) != HIGH_VAL) {
            app().renderer->xputtext(PX(UI_STATS, 162 + client().layout.stat_wide), PY(UI_STATS, 102), 1, "%7d",
                                     mana_needed(client().world.pl.mana[0] + client().screen.stat_raised[7]));
        }

        for (n = 0; n < client().layout.skill_rows; n++) {
            m = sorted_skill(n + client().screen.skill_pos).nr;
            if (!client().world.pl.skill[m][0]) {
                app().renderer->xputtext(PX(UI_STATS, 5), PY(UI_STATS, ui_row_top(8 + n) + 2), 1, "unused");
                continue;
            }
            app().renderer->xputtext(PX(UI_STATS, 5), PY(UI_STATS, ui_row_top(8 + n) + 2), 1, "%-16.16s  %3d",
                                     sorted_skill(n + client().screen.skill_pos).name,
                                     client().world.pl.skill[m][5] +
                                             client().screen.stat_raised[n + 8 + client().screen.skill_pos]);
            if (skill_needed(m, client().world.pl.skill[m][0] +
                                        client().screen.stat_raised[n + 8 + client().screen.skill_pos]) <=
                client().world.pl.points - client().screen.stat_points_used) {
                app().renderer->put_char(PX(UI_STATS, 136), PY(UI_STATS, ui_row_top(8 + n) + 2), 1, '+');
            }
            if (client().screen.stat_raised[n + 8 + client().screen.skill_pos] > 0) {
                app().renderer->put_char(PX(UI_STATS, 150), PY(UI_STATS, ui_row_top(8 + n) + 2), 1, '-');
            }
            if (skill_needed(m, client().world.pl.skill[m][0] +
                                        client().screen.stat_raised[n + 8 + client().screen.skill_pos]) != HIGH_VAL) {
                app().renderer->xputtext(
                        PX(UI_STATS, 162 + client().layout.stat_wide), PY(UI_STATS, ui_row_top(8 + n) + 2), 1, "%7d",
                        skill_needed(m, client().world.pl.skill[m][0] +
                                                client().screen.stat_raised[n + 8 + client().screen.skill_pos]));
            }
        }
    }

    // logtext
    if (client().chat.logtimer) {
        client().chat.logtimer--;
    } else {
        client().chat.logstart = 0;
    }

    for (y = 0; y < LL; y++) {
        app().renderer->puttext(PX(UI_LOG, 3), PY(UI_LOG, 4 + y * 10),
                                client().chat.logfont[LL - y - 1 + client().chat.logstart],
                                client().chat.logtext[LL - y - 1 + client().chat.logstart]);
    }

    client().chat.input[client().chat.in_len] = 0;
    if (client().chat.cur_pos - client().chat.view_pos > client().layout.log_cols - 4) {
        client().chat.view_pos = client().chat.cur_pos - (client().layout.log_cols - 4);
    }
    if (client().chat.cur_pos - 5 < client().chat.view_pos) {
        client().chat.view_pos = max(0, client().chat.cur_pos - 5);
    }
    /* the line from view_pos, at most the chat's width: input is 128 bytes, a modern
       chat line is wider (a copy of the whole width read past its end) */
    snprintf(buf, client().layout.log_cols, "%s", client().chat.input + client().chat.view_pos);

    if (client().layout.modern && !client().chat.chat_open) { /* the chat line is closed until Enter */
        app().renderer->puttext(PX(UI_LOG, 3), PY(UI_LOG, 9 + 10 * LL), 3, "Press Enter to chat");
    } else {
        app().renderer->puttext(PX(UI_LOG, 3), PY(UI_LOG, 9 + 10 * LL), 1, buf);
        app().renderer->put_char(PX(UI_LOG, 3 + 6 * (client().chat.cur_pos - client().chat.view_pos)),
                                 PY(UI_LOG, 9 + 10 * LL), 1, 127);
    }

    if (init) {
        if (client().world.show_shop) {
            client().world.show_look = 0;
        }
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
                tmp = lookup(client().input.selected_char, 0);
            } else {
                tmp = client().world.pl.name;
            }
            app().renderer->xputtext(
                    PX(UI_CHAR, client().layout.cg.text_x + (client().layout.cg.text_w - strlen(tmp) * 6) / 2),
                    PY(UI_CHAR, client().layout.cg.top_name_y), 1, "%s", tmp);

            if (client().world.pl.hp[5] > 0) {
                n = min(124, client().world.pl.hp[5] * 62 / client().world.pl.hp[5]);
            } else {
                n = 0;
            }
            vital_bar(0, n, (unsigned short)BLUE);

            if (client().world.pl.hp[5] > 0) {
                n = min(124, client().world.pl.a_hp * 62 / client().world.pl.hp[5]);
            } else {
                n = 0;
            }
            vital_bar(0, n, (unsigned short)GREEN);

            if (client().world.pl.end[5] > 0) {
                n = min(124, client().world.pl.end[5] * 62 / client().world.pl.end[5]);
            } else {
                n = 0;
            }
            vital_bar(1, n, (unsigned short)BLUE);
            if (client().world.pl.end[5] > 0) {
                n = min(124, client().world.pl.a_end * 62 / client().world.pl.end[5]);
            } else {
                n = 0;
            }
            vital_bar(1, n, (unsigned short)GREEN);

            if (client().world.pl.mana[5] > 0) {
                n = min(124, client().world.pl.mana[5] * 62 / client().world.pl.mana[5]);
            } else {
                n = 0;
            }
            vital_bar(2, n, (unsigned short)BLUE);

            if (client().world.pl.mana[5] > 0) {
                n = min(124, client().world.pl.a_mana * 62 / client().world.pl.mana[5]);
            } else {
                n = 0;
            }
            vital_bar(2, n, (unsigned short)GREEN);

            if (!client().world.show_shop) {
                app().renderer->copyspritex(10 + min(20, points2rank(client().world.pl.points_tot)),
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
                        PX(UI_CHAR,
                           client().layout.cg.text_x + (client().layout.cg.text_w -
                                                        strlen(rank[points2rank(client().world.pl.points_tot)]) * 6) /
                                                               2),
                        PY(UI_CHAR, client().layout.cg.rank_y), 1, "%s",
                        rank[points2rank(client().world.pl.points_tot)]);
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

            app().renderer->xputtext(PX(UI_CHAR, client().layout.cg.text_x +
                                                         (client().layout.cg.text_w -
                                                          strlen(rank[points2rank(client().world.look.points)]) * 6) /
                                                                 2),
                                     PY(UI_CHAR, client().layout.cg.rank_y), 1, "%s",
                                     rank[points2rank(client().world.look.points)]);
            app().renderer->xputtext(
                    PX(UI_CHAR, client().layout.cg.text_x +
                                        (client().layout.cg.text_w - strlen(client().world.look.name) * 6) / 2),
                    PY(UI_CHAR, client().layout.cg.name_y), 1, "%s", client().world.look.name);

            if (client().world.pl.hp[5]) {
                n = min(124, client().world.look.hp * 62 / client().world.pl.hp[5]);
            } else {
                n = 0;
            }
            vital_bar(0, n, (unsigned short)BLUE);

            if (client().world.pl.hp[5]) {
                n = min(124, client().world.look.a_hp * 62 / client().world.pl.hp[5]);
            } else {
                n = 0;
            }
            vital_bar(0, n, (unsigned short)RED);

            if (client().world.pl.end[5]) {
                n = min(124, client().world.look.end * 62 / client().world.pl.end[5]);
            } else {
                n = 0;
            }
            vital_bar(1, n, (unsigned short)BLUE);
            if (client().world.pl.end[5]) {
                n = min(124, client().world.look.a_end * 62 / client().world.pl.end[5]);
            } else {
                n = 0;
            }
            vital_bar(1, n, (unsigned short)RED);

            if (client().world.pl.mana[5]) {
                n = min(124, client().world.look.mana * 62 / client().world.pl.mana[5]);
            } else {
                n = 0;
            }
            vital_bar(2, n, (unsigned short)BLUE);
            if (client().world.pl.mana[5]) {
                n = min(124, client().world.look.a_mana * 62 / client().world.pl.mana[5]);
            } else {
                n = 0;
            }
            vital_bar(2, n, (unsigned short)RED);

            app().renderer->copyspritex(10 + min(20, points2rank(client().world.look.points)),
                                        PX(UI_CHAR, client().layout.cg.rank_x),
                                        PY(UI_CHAR, client().layout.cg.rank_spr_y), 0);
        }

        if (client().world.show_shop) {
            app().renderer->copyspritex(92, PX(UI_SHOP, 0), PY(UI_SHOP, 0), 0);
            for (n = 0; n < MAXSHOP; n++) {
                if (!client().world.shop.item[n]) {
                    continue;
                }
                if (client().input.hightlight == HL_SHOP && client().input.hightlight_sub == n) {
                    app().renderer->copyspritex(client().world.shop.item[n], PX(UI_SHOP, 2 + (n % 8) * 35),
                                                PY(UI_SHOP, 2 + (n / 8) * 35), 16);
                    if (client().world.shop.price[n]) {
                        app().renderer->xputtext(PX(UI_SHOP, 5), PY(UI_SHOP, 289), 1, "Sell: %dG %dS",
                                                 client().world.shop.price[n] / 100,
                                                 client().world.shop.price[n] % 100);
                    }
                } else {
                    app().renderer->copyspritex(client().world.shop.item[n], PX(UI_SHOP, 2 + (n % 8) * 35),
                                                PY(UI_SHOP, 2 + (n / 8) * 35), 0);
                }
            }
            if (client().world.pl.citem && client().world.shop.pl_price) {
                app().renderer->xputtext(PX(UI_SHOP, 5), PY(UI_SHOP, 299), 1, "Buy:  %dG %dS",
                                         client().world.shop.pl_price / 100, client().world.shop.pl_price % 100);
            }

            if (client().world.shop.sprite) {
                app().renderer->copyspritex_scaled(client().world.shop.sprite, PX(UI_CHAR, client().layout.cg.sprite_x),
                                                   PY(UI_CHAR, client().layout.cg.sprite_y), 0,
                                                   client().layout.cg.sprite_scale);
            }
            app().renderer->copyspritex(10 + min(20, points2rank(client().world.shop.points)),
                                        PX(UI_CHAR, client().layout.cg.rank_x),
                                        PY(UI_CHAR, client().layout.cg.rank_spr_y), 0);
            app().renderer->xputtext(PX(UI_CHAR, client().layout.cg.text_x +
                                                         (client().layout.cg.text_w -
                                                          strlen(rank[points2rank(client().world.shop.points)]) * 6) /
                                                                 2),
                                     PY(UI_CHAR, client().layout.cg.rank_y), 1, "%s",
                                     rank[points2rank(client().world.shop.points)]);
            app().renderer->xputtext(
                    PX(UI_CHAR, client().layout.cg.text_x +
                                        (client().layout.cg.text_w - strlen(client().world.shop.name) * 6) / 2),
                    PY(UI_CHAR, client().layout.cg.name_y), 1, "%s", client().world.shop.name);
        }
    }
}

struct looks {
    char known;
    char name[21];
    char proz;
    unsigned short id;
};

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
    int plr_sprite = 0, mapx = 0, mapy = 0; /* set and used only when init */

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
        plr_sprite = client().world.map[(TILEX / 2) + (TILEY / 2) * MAPX].obj2;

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

        app().renderer->show_map(client().world.xmap, mapy, mapx, client().layout.panels[UI_MINIMAP].x,
                                 client().layout.panels[UI_MINIMAP].y, client().layout.map_zoom);
    }

    eng_display_win(plr_sprite, init);
    if (init) {
        purse_panel.draw();
        log_scroll_draw();
        spells_draw();
        autowalk_draw();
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

// the chat's scroll bar (modern layout): the skill list's arrows and track
// from the frame, a green marker for where the chat is; only when the chat
// holds more lines than it shows. logstart: lines back from the newest.

static int log_scroll_max(void)
{
    int n;

    for (n = 0; n < XLL && client().chat.logtext[n][0]; n++) {
    }
    return max(0, n - LL);
}

void log_scroll_draw(void)
{
    int x = client().layout.panels[UI_LOGSCROLL].x, y = client().layout.panels[UI_LOGSCROLL].y,
        h = client().layout.panels[UI_LOGSCROLL].h, top = max(0, log_scroll_max());

    if (!client().layout.panels[UI_LOGSCROLL].w || !top) {
        return;
    }
    app().renderer->sprite_rect(1, 205, 182, 15, 14, x, y, 15, h);           /* the track */
    app().renderer->sprite_rect(1, 205, 112, 15, 42, x, y, 15, 42);          /* up: back */
    app().renderer->sprite_rect(1, 205, 210, 15, 42, x, y + h - 42, 15, 42); /* down: forward */
    app().renderer->showbar(x + 2, y + 42 + (h - 84 - 11) * (top - min(client().chat.logstart, top)) / top, 11, 11,
                            (unsigned short)GREEN);
}

int log_scroll_mouse(int x, int y, int state)
{
    int top = log_scroll_max(), h = client().layout.panels[UI_LOGSCROLL].h;

    if (!client().layout.panels[UI_LOGSCROLL].w || !top || !ui_inside(UI_LOGSCROLL, x, y)) {
        return 0;
    }
    if (state == MS_LB_UP) {
        y -= client().layout.panels[UI_LOGSCROLL].y;
        if (y < 42) {
            client().chat.logstart = min(top, client().chat.logstart + 3);
        } else if (y >= h - 42) {
            client().chat.logstart = max(0, client().chat.logstart - 3);
        } else { /* the track: jump there (top = the oldest) */
            client().chat.logstart = top - min(top, max(0, (y - 42) * top / max(1, h - 84 - 11)));
        }
        client().chat.logtimer = TICKS * 30;
        app().sound->play("sfx/click.wav", -1000, 0);
    }
    return 1;
}

// DISPLAY: TEXT OUTPUT

void tlog(char *text, char font)
{
    int n, panic = 0;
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

    while (panic++ < XLL) {
        do_msg();
        memmove(client().chat.logtext[1], client().chat.logtext[0], XLL * UI_LOG_WIDTH - UI_LOG_WIDTH);
        memmove(&client().chat.logfont[1], &client().chat.logfont[0], XLL - 1);
        memcpy(client().chat.logtext[0], text, min((size_t)UI_LOG_WIDTH - 1, strlen(text) + 1));
        client().chat.logfont[0] = font;
        client().chat.logtext[0][UI_LOG_WIDTH - 1] = 0;
        if (strlen(text) < (size_t)(XS - 1)) {
            return;
        }
        for (n = XS - 1; n > 0; n--) {
            if (client().chat.logtext[0][n] == ' ') {
                break;
            }
        }
        if (n != 0) {
            client().chat.logtext[0][n] = 0;
            text += n + 1;
        } else {
            text += XS - 1;
        }
    }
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

static const unsigned char speedtab[20][20] = {
        //  1 2 3 4 5 6 7 8 9 0 1 2 3 4 5 6 7 8 9 0
        {1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1}, //20
        {1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1}, //19
        {1, 1, 1, 1, 1, 0, 1, 1, 1, 1, 1, 1, 1, 1, 0, 1, 1, 1, 1, 1}, //18
        {1, 1, 1, 0, 1, 1, 1, 1, 1, 0, 1, 1, 1, 1, 1, 1, 0, 1, 1, 1}, //17
        {1, 1, 0, 1, 1, 1, 1, 0, 1, 1, 1, 1, 0, 1, 1, 1, 1, 0, 1, 1}, //16
        {1, 1, 0, 1, 1, 1, 0, 1, 1, 1, 0, 1, 1, 1, 0, 1, 1, 1, 0, 1}, //15
        {1, 0, 1, 1, 0, 1, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1}, //14
        {1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0}, //13
        {0, 1, 1, 0, 1, 1, 0, 1, 0, 1, 1, 0, 1, 1, 0, 1, 0, 1, 0, 1}, //12
        {0, 1, 0, 1, 0, 1, 0, 1, 1, 0, 1, 0, 1, 0, 1, 0, 1, 1, 0, 1}, //11
        {1, 0, 1, 0, 1, 0, 1, 0, 1, 0, 1, 0, 1, 0, 1, 0, 1, 0, 1, 0}, //10
        {1, 0, 1, 0, 1, 0, 1, 0, 0, 1, 0, 1, 0, 1, 0, 1, 0, 0, 1, 0}, //9
        {1, 0, 0, 1, 0, 0, 1, 0, 1, 0, 0, 1, 0, 0, 1, 0, 1, 0, 1, 0}, //8
        {0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 1}, //7
        {0, 1, 0, 0, 1, 0, 0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0}, //6
        {0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 1, 0}, //5
        {0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0}, //4
        {0, 0, 0, 1, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0}, //3
        {0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0}, //2
        {0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}  //1
};

int speedo(int n)
{
    return speedtab[client().world.map[n].ch_speed][client().world.ctick];
}

int speedstep(int n, int d, int s, int update)
{
    int hard_step;
    int soft_step;
    int total_step;
    int speed;
    int dist;
    int z, m;

    speed = client().world.map[n].ch_speed;
    hard_step = client().world.map[n].ch_status - d;

    if (!update) {
        return 32 * hard_step / s;
    }

    z = client().world.ctick;
    soft_step = 0;
    m = hard_step;

    while (m) {
        z--;
        if (z < 0) {
            z = 19;
        }
        soft_step++;
        if (speedtab[speed][z]) {
            m--;
        }
    }
    while (1) {
        z--;
        if (z < 0) {
            z = 19;
        }
        if (speedtab[speed][z]) {
            break;
        }
        soft_step++;
    }

    z = client().world.ctick;
    total_step = soft_step;
    m = s - hard_step;

    while (1) {
        if (speedtab[speed][z]) {
            m--;
        }
        if (m < 1) {
            break;
        }
        z++;
        if (z > 19) {
            z = 0;
        }
        total_step++;
    }
    dist = 32 * (soft_step) / (total_step + 1);

    return dist;
}
//  0, 1, 2, 3, 4, 5, 6, 7, 8, 9,10
static const int stattab[] = {0, 1, 1, 6, 6, 2, 3, 4, 5, 7, 4};

#define do_idle(ani, sprite) (sprite == 22480 ? ani : 0)

int eng_char(int n)
{
    int tmp, update = 1;

    if (client().world.map[n].flags & STUNNED) {
        update = 0;
    }

    switch (client().world.map[n].ch_status) {
    // idle up
    case 0:
        client().world.map[n].obj_xoff = 0;
        client().world.map[n].obj_yoff = 0;
        client().world.map[n].idle_ani++;
        if (client().world.map[n].idle_ani > 7) {
            client().world.map[n].idle_ani = 0;
        }
        return client().world.map[n].ch_sprite + 0 +
               do_idle(client().world.map[n].idle_ani, client().world.map[n].ch_sprite);
    // idle down
    case 1:
        client().world.map[n].obj_xoff = 0;
        client().world.map[n].obj_yoff = 0;
        if (speedo(n) && update) {
            client().world.map[n].idle_ani++;
            if (client().world.map[n].idle_ani > 7) {
                client().world.map[n].idle_ani = 0;
            }
        }
        return client().world.map[n].ch_sprite + 8 +
               do_idle(client().world.map[n].idle_ani, client().world.map[n].ch_sprite);
    // idle left
    case 2:
        client().world.map[n].obj_xoff = 0;
        client().world.map[n].obj_yoff = 0;
        if (speedo(n) && update) {
            client().world.map[n].idle_ani++;
            if (client().world.map[n].idle_ani > 7) {
                client().world.map[n].idle_ani = 0;
            }
        }
        return client().world.map[n].ch_sprite + 16 +
               do_idle(client().world.map[n].idle_ani, client().world.map[n].ch_sprite);
    // idle right
    case 3:
        client().world.map[n].obj_xoff = 0;
        client().world.map[n].obj_yoff = 0;
        if (speedo(n) && update) {
            client().world.map[n].idle_ani++;
            if (client().world.map[n].idle_ani > 7) {
                client().world.map[n].idle_ani = 0;
            }
        }
        return client().world.map[n].ch_sprite + 24 +
               do_idle(client().world.map[n].idle_ani, client().world.map[n].ch_sprite);

    // idle left-up
    case 4:
        client().world.map[n].obj_xoff = 0;
        client().world.map[n].obj_yoff = 0;
        if (speedo(n) && update) {
            client().world.map[n].idle_ani++;
            if (client().world.map[n].idle_ani > 7) {
                client().world.map[n].idle_ani = 0;
            }
        }
        return client().world.map[n].ch_sprite + 32 +
               do_idle(client().world.map[n].idle_ani, client().world.map[n].ch_sprite);
    // idle left-down
    case 5:
        client().world.map[n].obj_xoff = 0;
        client().world.map[n].obj_yoff = 0;
        if (speedo(n) && update) {
            client().world.map[n].idle_ani++;
            if (client().world.map[n].idle_ani > 7) {
                client().world.map[n].idle_ani = 0;
            }
        }
        return client().world.map[n].ch_sprite + 40 +
               do_idle(client().world.map[n].idle_ani, client().world.map[n].ch_sprite);
    // idle right-up
    case 6:
        client().world.map[n].obj_xoff = 0;
        client().world.map[n].obj_yoff = 0;
        if (speedo(n) && update) {
            client().world.map[n].idle_ani++;
            if (client().world.map[n].idle_ani > 7) {
                client().world.map[n].idle_ani = 0;
            }
        }
        return client().world.map[n].ch_sprite + 48 +
               do_idle(client().world.map[n].idle_ani, client().world.map[n].ch_sprite);
    // idle right-down
    case 7:
        client().world.map[n].obj_xoff = 0;
        client().world.map[n].obj_yoff = 0;
        if (speedo(n) && update) {
            client().world.map[n].idle_ani++;
            if (client().world.map[n].idle_ani > 7) {
                client().world.map[n].idle_ani = 0;
            }
        }
        return client().world.map[n].ch_sprite + 56 +
               do_idle(client().world.map[n].idle_ani, client().world.map[n].ch_sprite);

    // walk up
    case 16:
    case 17:
    case 18:
    case 19:
    case 20:
    case 21:
    case 22:
        client().world.map[n].obj_xoff = -speedstep(n, 16, 8, update) / 2;
        client().world.map[n].obj_yoff = speedstep(n, 16, 8, update) / 4;
        tmp = client().world.map[n].ch_sprite + (client().world.map[n].ch_status - 16) + 64;
        if (speedo(n) && update) {
            client().world.map[n].ch_status++;
        }
        return tmp;
    case 23:
        client().world.map[n].obj_xoff = -speedstep(n, 16, 8, update) / 2;
        client().world.map[n].obj_yoff = speedstep(n, 16, 8, update) / 4;
        tmp = client().world.map[n].ch_sprite + (client().world.map[n].ch_status - 16) + 64;
        if (speedo(n) && update) {
            client().world.map[n].ch_status = 16;
        }
        return tmp;

    // walk down
    case 24:
    case 25:
    case 26:
    case 27:
    case 28:
    case 29:
    case 30:
        client().world.map[n].obj_xoff = speedstep(n, 24, 8, update) / 2;
        client().world.map[n].obj_yoff = -speedstep(n, 24, 8, update) / 4;
        tmp = client().world.map[n].ch_sprite + (client().world.map[n].ch_status - 24) + 72;
        if (speedo(n) && update) {
            client().world.map[n].ch_status++;
        }
        return tmp;
    case 31:
        client().world.map[n].obj_xoff = speedstep(n, 24, 8, update) / 2;
        client().world.map[n].obj_yoff = -speedstep(n, 24, 8, update) / 4;
        tmp = client().world.map[n].ch_sprite + (client().world.map[n].ch_status - 24) + 72;
        if (speedo(n) && update) {
            client().world.map[n].ch_status = 24;
        }
        return tmp;

    // walk left
    case 32:
    case 33:
    case 34:
    case 35:
    case 36:
    case 37:
    case 38:
        client().world.map[n].obj_xoff = -speedstep(n, 32, 8, update) / 2;
        client().world.map[n].obj_yoff = -speedstep(n, 32, 8, update) / 4;
        tmp = client().world.map[n].ch_sprite + (client().world.map[n].ch_status - 32) + 80;
        if (speedo(n) && update) {
            client().world.map[n].ch_status++;
        }
        return tmp;
    case 39:
        client().world.map[n].obj_xoff = -speedstep(n, 32, 8, update) / 2;
        client().world.map[n].obj_yoff = -speedstep(n, 32, 8, update) / 4;
        tmp = client().world.map[n].ch_sprite + (client().world.map[n].ch_status - 32) + 80;
        if (speedo(n) && update) {
            client().world.map[n].ch_status = 32;
        }
        return tmp;

    // walk right
    case 40:
    case 41:
    case 42:
    case 43:
    case 44:
    case 45:
    case 46:
        client().world.map[n].obj_xoff = speedstep(n, 40, 8, update) / 2;
        client().world.map[n].obj_yoff = speedstep(n, 40, 8, update) / 4;
        tmp = client().world.map[n].ch_sprite + (client().world.map[n].ch_status - 40) + 88;
        if (speedo(n) && update) {
            client().world.map[n].ch_status++;
        }
        return tmp;
    case 47:
        client().world.map[n].obj_xoff = speedstep(n, 40, 8, update) / 2;
        client().world.map[n].obj_yoff = speedstep(n, 40, 8, update) / 4;
        tmp = client().world.map[n].ch_sprite + (client().world.map[n].ch_status - 40) + 88;
        if (speedo(n) && update) {
            client().world.map[n].ch_status = 40;
        }
        return tmp;

    // left+up
    case 48:
    case 49:
    case 50:
    case 51:
    case 52:
    case 53:
    case 54:
    case 55:
    case 56:
    case 57:
    case 58:
        client().world.map[n].obj_xoff = -speedstep(n, 48, 12, update);
        client().world.map[n].obj_yoff = 0;
        tmp = client().world.map[n].ch_sprite + (client().world.map[n].ch_status - 48) * 8 / 12 + 96;
        if (speedo(n) && update) {
            client().world.map[n].ch_status++;
        }
        return tmp;
    case 59:
        client().world.map[n].obj_xoff = -speedstep(n, 48, 12, update);
        client().world.map[n].obj_yoff = 0;
        tmp = client().world.map[n].ch_sprite + (client().world.map[n].ch_status - 48) * 8 / 12 + 96;
        if (speedo(n) && update) {
            client().world.map[n].ch_status = 48;
        }
        return tmp;

    // left+down
    case 60:
    case 61:
    case 62:
    case 63:
    case 64:
    case 65:
    case 66:
    case 67:
    case 68:
    case 69:
    case 70:
        client().world.map[n].obj_xoff = 0;
        client().world.map[n].obj_yoff = -speedstep(n, 60, 12, update) / 2;
        tmp = client().world.map[n].ch_sprite + (client().world.map[n].ch_status - 60) * 8 / 12 + 104;
        if (speedo(n) && update) {
            client().world.map[n].ch_status++;
        }
        return tmp;
    case 71:
        client().world.map[n].obj_xoff = 0;
        client().world.map[n].obj_yoff = -speedstep(n, 60, 12, update) / 2;
        tmp = client().world.map[n].ch_sprite + (client().world.map[n].ch_status - 60) * 8 / 12 + 104;
        if (speedo(n) && update) {
            client().world.map[n].ch_status = 60;
        }
        return tmp;

    // right+up
    case 72:
    case 73:
    case 74:
    case 75:
    case 76:
    case 77:
    case 78:
    case 79:
    case 80:
    case 81:
    case 82:
        client().world.map[n].obj_xoff = 0;
        client().world.map[n].obj_yoff = speedstep(n, 72, 12, update) / 2;
        tmp = client().world.map[n].ch_sprite + (client().world.map[n].ch_status - 72) * 8 / 12 + 112;
        if (speedo(n) && update) {
            client().world.map[n].ch_status++;
        }
        return tmp;
    case 83:
        client().world.map[n].obj_xoff = 0;
        client().world.map[n].obj_yoff = speedstep(n, 72, 12, update) / 2;
        tmp = client().world.map[n].ch_sprite + (client().world.map[n].ch_status - 72) * 8 / 12 + 112;
        if (speedo(n) && update) {
            client().world.map[n].ch_status = 72;
        }
        return tmp;

    // right+down
    case 84:
    case 85:
    case 86:
    case 87:
    case 88:
    case 89:
    case 90:
    case 91:
    case 92:
    case 93:
    case 94:
        client().world.map[n].obj_xoff = speedstep(n, 84, 12, update);
        client().world.map[n].obj_yoff = 0;
        tmp = client().world.map[n].ch_sprite + (client().world.map[n].ch_status - 84) * 8 / 12 + 120;
        if (speedo(n) && update) {
            client().world.map[n].ch_status++;
        }
        return tmp;
    case 95:
        client().world.map[n].obj_xoff = speedstep(n, 84, 12, update);
        client().world.map[n].obj_yoff = 0;
        tmp = client().world.map[n].ch_sprite + (client().world.map[n].ch_status - 84) * 8 / 12 + 120;
        if (speedo(n) && update) {
            client().world.map[n].ch_status = 84;
        }
        return tmp;

    // turn up to left-up
    case 96:
    case 97:
    case 98:
        client().world.map[n].obj_xoff = 0;
        client().world.map[n].obj_yoff = 0;
        tmp = client().world.map[n].ch_sprite + (client().world.map[n].ch_status - 96) + 128;
        if (speedo(n) && update) {
            client().world.map[n].ch_status++;
        }
        return tmp;
    case 99:
        client().world.map[n].obj_xoff = 0;
        client().world.map[n].obj_yoff = 0;
        tmp = client().world.map[n].ch_sprite + (client().world.map[n].ch_status - 96) + 128;
        if (speedo(n) && update) {
            client().world.map[n].ch_status = 96;
        }
        return tmp;

    // turn left-up to up
    case 100:
    case 101:
    case 102:
        client().world.map[n].obj_xoff = 0;
        client().world.map[n].obj_yoff = 0;
        tmp = client().world.map[n].ch_sprite + (client().world.map[n].ch_status - 100) + 132;
        if (speedo(n) && update) {
            client().world.map[n].ch_status++;
        }
        return tmp;
    case 103:
        client().world.map[n].obj_xoff = 0;
        client().world.map[n].obj_yoff = 0;
        tmp = client().world.map[n].ch_sprite + (client().world.map[n].ch_status - 100) + 132;
        if (speedo(n) && update) {
            client().world.map[n].ch_status = 100;
        }
        return tmp;

    // turn up to right-up
    case 104:
    case 105:
    case 106:
        client().world.map[n].obj_xoff = 0;
        client().world.map[n].obj_yoff = 0;
        tmp = client().world.map[n].ch_sprite + (client().world.map[n].ch_status - 104) + 136;
        if (speedo(n) && update) {
            client().world.map[n].ch_status++;
        }
        return tmp;
    case 107:
        tmp = client().world.map[n].ch_sprite + (client().world.map[n].ch_status - 104) + 136;
        if (speedo(n) && update) {
            client().world.map[n].ch_status = 104;
        }
        return tmp;

    // turn right-up to right
    case 108:
    case 109:
    case 110:
        client().world.map[n].obj_xoff = 0;
        client().world.map[n].obj_yoff = 0;
        tmp = client().world.map[n].ch_sprite + (client().world.map[n].ch_status - 108) + 140;
        if (speedo(n) && update) {
            client().world.map[n].ch_status++;
        }
        return tmp;
    case 111:
        tmp = client().world.map[n].ch_sprite + (client().world.map[n].ch_status - 108) + 140;
        if (speedo(n) && update) {
            client().world.map[n].ch_status = 108;
        }
        return tmp;

    // turn down to left-down
    case 112:
    case 113:
    case 114:
        client().world.map[n].obj_xoff = 0;
        client().world.map[n].obj_yoff = 0;
        tmp = client().world.map[n].ch_sprite + (client().world.map[n].ch_status - 112) + 144;
        if (speedo(n) && update) {
            client().world.map[n].ch_status++;
        }
        return tmp;
    case 115:
        tmp = client().world.map[n].ch_sprite + (client().world.map[n].ch_status - 112) + 144;
        if (speedo(n) && update) {
            client().world.map[n].ch_status = 112;
        }
        return tmp;

    // turn left-down to left
    case 116:
    case 117:
    case 118:
        client().world.map[n].obj_xoff = 0;
        client().world.map[n].obj_yoff = 0;
        tmp = client().world.map[n].ch_sprite + (client().world.map[n].ch_status - 116) + 148;
        if (speedo(n) && update) {
            client().world.map[n].ch_status++;
        }
        return tmp;
    case 119:
        client().world.map[n].obj_xoff = 0;
        client().world.map[n].obj_yoff = 0;
        tmp = client().world.map[n].ch_sprite + (client().world.map[n].ch_status - 116) + 148;
        if (speedo(n) && update) {
            client().world.map[n].ch_status = 116;
        }
        return tmp;

    // turn down to right-down
    case 120:
    case 121:
    case 122:
        client().world.map[n].obj_xoff = 0;
        client().world.map[n].obj_yoff = 0;
        tmp = client().world.map[n].ch_sprite + (client().world.map[n].ch_status - 120) + 152;
        if (speedo(n) && update) {
            client().world.map[n].ch_status++;
        }
        return tmp;
    case 123:
        tmp = client().world.map[n].ch_sprite + (client().world.map[n].ch_status - 120) + 152;
        if (speedo(n) && update) {
            client().world.map[n].ch_status = 120;
        }
        return tmp;

    // turn right-down to down
    case 124:
    case 125:
    case 126:
        client().world.map[n].obj_xoff = 0;
        client().world.map[n].obj_yoff = 0;
        tmp = client().world.map[n].ch_sprite + (client().world.map[n].ch_status - 124) + 156;
        if (speedo(n) && update) {
            client().world.map[n].ch_status++;
        }
        return tmp;
    case 127:
        client().world.map[n].obj_xoff = 0;
        client().world.map[n].obj_yoff = 0;
        tmp = client().world.map[n].ch_sprite + (client().world.map[n].ch_status - 124) + 156;
        if (speedo(n) && update) {
            client().world.map[n].ch_status = 124;
        }
        return tmp;

    // turn left to left-up
    case 128:
    case 129:
    case 130:
        client().world.map[n].obj_xoff = 0;
        client().world.map[n].obj_yoff = 0;
        tmp = client().world.map[n].ch_sprite + (client().world.map[n].ch_status - 128) + 160;
        if (speedo(n) && update) {
            client().world.map[n].ch_status++;
        }
        return tmp;
    case 131:
        tmp = client().world.map[n].ch_sprite + (client().world.map[n].ch_status - 128) + 160;
        if (speedo(n) && update) {
            client().world.map[n].ch_status = 128;
        }
        return tmp;

    // turn left-up to up
    case 132:
    case 133:
    case 134:
        client().world.map[n].obj_xoff = 0;
        client().world.map[n].obj_yoff = 0;
        tmp = client().world.map[n].ch_sprite + (client().world.map[n].ch_status - 132) + 164;
        if (speedo(n) && update) {
            client().world.map[n].ch_status++;
        }
        return tmp;
    case 135:
        client().world.map[n].obj_xoff = 0;
        client().world.map[n].obj_yoff = 0;
        tmp = client().world.map[n].ch_sprite + (client().world.map[n].ch_status - 132) + 164;
        if (speedo(n) && update) {
            client().world.map[n].ch_status = 132;
        }
        return tmp;

    // turn left to left-down
    case 136:
    case 137:
    case 138:
        client().world.map[n].obj_xoff = 0;
        client().world.map[n].obj_yoff = 0;
        tmp = client().world.map[n].ch_sprite + (client().world.map[n].ch_status - 136) + 168;
        if (speedo(n) && update) {
            client().world.map[n].ch_status++;
        }
        return tmp;
    case 139:
        tmp = client().world.map[n].ch_sprite + (client().world.map[n].ch_status - 136) + 168;
        if (speedo(n) && update) {
            client().world.map[n].ch_status = 136;
        }
        return tmp;

    // turn left-down to down
    case 140:
    case 141:
    case 142:
        client().world.map[n].obj_xoff = 0;
        client().world.map[n].obj_yoff = 0;
        tmp = client().world.map[n].ch_sprite + (client().world.map[n].ch_status - 140) + 172;
        if (speedo(n) && update) {
            client().world.map[n].ch_status++;
        }
        return tmp;
    case 143:
        client().world.map[n].obj_xoff = 0;
        client().world.map[n].obj_yoff = 0;
        tmp = client().world.map[n].ch_sprite + (client().world.map[n].ch_status - 140) + 172;
        if (speedo(n) && update) {
            client().world.map[n].ch_status = 140;
        }
        return tmp;

    // turn right to right-up
    case 144:
    case 145:
    case 146:
        client().world.map[n].obj_xoff = 0;
        client().world.map[n].obj_yoff = 0;
        tmp = client().world.map[n].ch_sprite + (client().world.map[n].ch_status - 144) + 176;
        if (speedo(n) && update) {
            client().world.map[n].ch_status++;
        }
        return tmp;
    case 147:
        tmp = client().world.map[n].ch_sprite + (client().world.map[n].ch_status - 144) + 176;
        if (speedo(n) && update) {
            client().world.map[n].ch_status = 144;
        }
        return tmp;

    // turn right-up to up
    case 148:
    case 149:
    case 150:
        client().world.map[n].obj_xoff = 0;
        client().world.map[n].obj_yoff = 0;
        tmp = client().world.map[n].ch_sprite + (client().world.map[n].ch_status - 148) + 180;
        if (speedo(n) && update) {
            client().world.map[n].ch_status++;
        }
        return tmp;
    case 151:
        client().world.map[n].obj_xoff = 0;
        client().world.map[n].obj_yoff = 0;
        tmp = client().world.map[n].ch_sprite + (client().world.map[n].ch_status - 148) + 180;
        if (speedo(n) && update) {
            client().world.map[n].ch_status = 148;
        }
        return tmp;

    // turn right to right-down
    case 152:
    case 153:
    case 154:
        client().world.map[n].obj_xoff = 0;
        client().world.map[n].obj_yoff = 0;
        tmp = client().world.map[n].ch_sprite + (client().world.map[n].ch_status - 152) + 184;
        if (speedo(n) && update) {
            client().world.map[n].ch_status++;
        }
        return tmp;
    case 155:
        tmp = client().world.map[n].ch_sprite + (client().world.map[n].ch_status - 152) + 184;
        if (speedo(n) && update) {
            client().world.map[n].ch_status = 152;
        }
        return tmp;

    // turn right-down to down
    case 156:
    case 157:
    case 158:
        client().world.map[n].obj_xoff = 0;
        client().world.map[n].obj_yoff = 0;
        tmp = client().world.map[n].ch_sprite + (client().world.map[n].ch_status - 156) + 188;
        if (speedo(n) && update) {
            client().world.map[n].ch_status++;
        }
        return tmp;
    case 159:
        client().world.map[n].obj_xoff = 0;
        client().world.map[n].obj_yoff = 0;
        tmp = client().world.map[n].ch_sprite + (client().world.map[n].ch_status - 156) + 188;
        if (speedo(n) && update) {
            client().world.map[n].ch_status = 156;
        }
        return tmp;

    // misc up
    case 160:
    case 161:
    case 162:
    case 163:
    case 164:
    case 165:
    case 166:
        client().world.map[n].obj_xoff = 0;
        client().world.map[n].obj_yoff = 0;
        tmp = client().world.map[n].ch_sprite + (client().world.map[n].ch_status - 160) + 192 +
              ((int)(stattab[client().world.map[n].ch_stat_off]) << 5);
        if (speedo(n) && update) {
            client().world.map[n].ch_status++;
        }
        return tmp;
    case 167:
        client().world.map[n].obj_xoff = 0;
        client().world.map[n].obj_yoff = 0;
        tmp = client().world.map[n].ch_sprite + (client().world.map[n].ch_status - 160) + 192 +
              ((int)(stattab[client().world.map[n].ch_stat_off]) << 5);
        if (speedo(n) && update) {
            client().world.map[n].ch_status = 160;
        }
        return tmp;

    // misc down
    case 168:
    case 169:
    case 170:
    case 171:
    case 172:
    case 173:
    case 174:
        client().world.map[n].obj_xoff = 0;
        client().world.map[n].obj_yoff = 0;
        tmp = client().world.map[n].ch_sprite + (client().world.map[n].ch_status - 168) + 200 +
              ((int)(stattab[client().world.map[n].ch_stat_off]) << 5);
        if (speedo(n) && update) {
            client().world.map[n].ch_status++;
        }
        return tmp;
    case 175:
        client().world.map[n].obj_xoff = 0;
        client().world.map[n].obj_yoff = 0;
        tmp = client().world.map[n].ch_sprite + (client().world.map[n].ch_status - 168) + 200 +
              ((int)(stattab[client().world.map[n].ch_stat_off]) << 5);
        if (speedo(n) && update) {
            client().world.map[n].ch_status = 168;
        }
        return tmp;

    // misc left
    case 176:
    case 177:
    case 178:
    case 179:
    case 180:
    case 181:
    case 182:
        client().world.map[n].obj_xoff = 0;
        client().world.map[n].obj_yoff = 0;
        tmp = client().world.map[n].ch_sprite + (client().world.map[n].ch_status - 176) + 208 +
              ((int)(stattab[client().world.map[n].ch_stat_off]) << 5);
        if (speedo(n) && update) {
            client().world.map[n].ch_status++;
        }
        return tmp;
    case 183:
        client().world.map[n].obj_xoff = 0;
        client().world.map[n].obj_yoff = 0;
        tmp = client().world.map[n].ch_sprite + (client().world.map[n].ch_status - 176) + 208 +
              ((int)(stattab[client().world.map[n].ch_stat_off]) << 5);
        if (speedo(n) && update) {
            client().world.map[n].ch_status = 176;
        }
        return tmp;

    // misc right
    case 184:
    case 185:
    case 186:
    case 187:
    case 188:
    case 189:
    case 190:
        client().world.map[n].obj_xoff = 0;
        client().world.map[n].obj_yoff = 0;
        tmp = client().world.map[n].ch_sprite + (client().world.map[n].ch_status - 184) + 216 +
              ((int)(stattab[client().world.map[n].ch_stat_off]) << 5);
        if (speedo(n) && update) {
            client().world.map[n].ch_status++;
        }
        return tmp;
    case 191:
        client().world.map[n].obj_xoff = 0;
        client().world.map[n].obj_yoff = 0;
        tmp = client().world.map[n].ch_sprite + (client().world.map[n].ch_status - 184) + 216 +
              ((int)(stattab[client().world.map[n].ch_stat_off]) << 5);
        if (speedo(n) && update) {
            client().world.map[n].ch_status = 184;
        }
        return tmp;

    default:
        xlog(0, "Unknown ch_status %d", client().world.map[n].ch_status);
        return client().world.map[n].ch_sprite;
    }
}

int eng_item(int n)
{
    switch (client().world.map[n].it_status) {
    case 0:
        return client().world.map[n].it_sprite;
    case 1:
        return client().world.map[n].it_sprite;

    // four sprite animation, 2-step
    case 2:
        if (speedtab[10][client().world.ctick]) {
            client().world.map[n].it_status++;
        }
        return client().world.map[n].it_sprite;

    case 3:
        if (speedtab[10][client().world.ctick]) {
            client().world.map[n].it_status++;
        }
        return client().world.map[n].it_sprite + 2;

    case 4:
        if (speedtab[10][client().world.ctick]) {
            client().world.map[n].it_status++;
        }
        return client().world.map[n].it_sprite + 4;

    case 5:
        if (speedtab[10][client().world.ctick]) {
            client().world.map[n].it_status = 2;
        }
        return client().world.map[n].it_sprite + 6;

    // two sprite animation, 1-step
    case 6:
        if (speedtab[10][client().world.ctick]) {
            client().world.map[n].it_status++;
        }
        return client().world.map[n].it_sprite;

    case 7:
        if (speedtab[10][client().world.ctick]) {
            client().world.map[n].it_status = 6;
        }
        return client().world.map[n].it_sprite + 1;

    // eight sprite animation, 1-step
    case 8:
        if (speedtab[10][client().world.ctick]) {
            client().world.map[n].it_status++;
        }
        return client().world.map[n].it_sprite;

    case 9:
        if (speedtab[10][client().world.ctick]) {
            client().world.map[n].it_status++;
        }
        return client().world.map[n].it_sprite + 1;

    case 10:
        if (speedtab[10][client().world.ctick]) {
            client().world.map[n].it_status++;
        }
        return client().world.map[n].it_sprite + 2;

    case 11:
        if (speedtab[10][client().world.ctick]) {
            client().world.map[n].it_status++;
        }
        return client().world.map[n].it_sprite + 3;

    case 12:
        if (speedtab[10][client().world.ctick]) {
            client().world.map[n].it_status++;
        }
        return client().world.map[n].it_sprite + 4;

    case 13:
        if (speedtab[10][client().world.ctick]) {
            client().world.map[n].it_status++;
        }
        return client().world.map[n].it_sprite + 5;

    case 14:
        if (speedtab[10][client().world.ctick]) {
            client().world.map[n].it_status++;
        }
        return client().world.map[n].it_sprite + 6;

    case 15:
        if (speedtab[10][client().world.ctick]) {
            client().world.map[n].it_status = 8;
        }
        return client().world.map[n].it_sprite + 7;

    // five sprite animation, 1-step, random
    case 16:
        if (speedtab[10][client().world.ctick]) {
            client().world.map[n].it_status++;
        }
        return client().world.map[n].it_sprite;

    case 17:
        if (speedtab[10][client().world.ctick]) {
            client().world.map[n].it_status++;
        }
        return client().world.map[n].it_sprite + 1;

    case 18:
        if (speedtab[10][client().world.ctick]) {
            client().world.map[n].it_status++;
        }
        return client().world.map[n].it_sprite + 2;

    case 19:
        if (speedtab[10][client().world.ctick]) {
            client().world.map[n].it_status++;
        }
        return client().world.map[n].it_sprite + 3;

    case 20:
        if (speedtab[10][client().world.ctick]) {
            client().world.map[n].it_status = 16;
        }
        return client().world.map[n].it_sprite + 4;

    case 21:
        return client().world.map[n].it_sprite + (client().world.ticker & 63);

    default:
        xlog(0, "Unknown it_status");
        return client().world.map[n].it_sprite;
    }
}

void engine_tick(void)
{
    int n, tmp;

    client().world.ticker++;

    for (n = 0; n < TILEX * TILEY; n++) {
        client().world.map[n].back = 0;
        client().world.map[n].obj1 = 0;
        client().world.map[n].obj2 = 0;
        client().world.map[n].ovl_xoff = 0;
        client().world.map[n].ovl_yoff = 0;
    }

    for (n = 0; n < TILEX * TILEY; n++) {
        client().world.map[n].back = client().world.map[n].ba_sprite;

        // item
        if (client().world.map[n].it_sprite) {
            tmp = eng_item(n);
            client().world.map[n].obj1 = tmp;
        }

        // character
        if (client().world.map[n].ch_sprite) {
            tmp = eng_char(n);
            client().world.map[n].obj2 = tmp;
        }
    }
}

void send_opt(void)
{
    unsigned char buf[16] = {0};
    int n;

    buf[0] = CL_CMD_SETUSER;

    switch (client().net.opt_step) {
    case 0:
        buf[1] = 0;
        buf[2] = 0;
        for (n = 0; n < 13; n++) {
            buf[n + 3] = client().settings.pdata.cname[n];
        }
        xlog(1, "Transfering user data...");
        break;
    case 1:
        buf[1] = 0;
        buf[2] = 13;
        for (n = 0; n < 13; n++) {
            buf[n + 3] = client().settings.pdata.cname[n + 13];
        }
        break;
    case 2:
        buf[1] = 0;
        buf[2] = 26;
        for (n = 0; n < 13; n++) {
            buf[n + 3] = client().settings.pdata.cname[n + 26];
        }
        break;
    case 3:
        buf[1] = 0;
        buf[2] = 39;
        for (n = 0; n < 13; n++) {
            buf[n + 3] = client().settings.pdata.cname[n + 39];
        }
        break;
    case 4:
        buf[1] = 0;
        buf[2] = 52;
        for (n = 0; n < 13; n++) {
            buf[n + 3] = client().settings.pdata.cname[n + 52];
        }
        break;
    case 5:
        buf[1] = 0;
        buf[2] = 65;
        for (n = 0; n < 13; n++) {
            buf[n + 3] = client().settings.pdata.cname[n + 65];
        }
        break;

    case 6:
        buf[1] = 1;
        buf[2] = 0;
        for (n = 0; n < 13; n++) {
            buf[n + 3] = client().settings.pdata.desc[n];
        }
        break;
    case 7:
        buf[1] = 1;
        buf[2] = 13;
        for (n = 0; n < 13; n++) {
            buf[n + 3] = client().settings.pdata.desc[n + 13];
        }
        break;
    case 8:
        buf[1] = 1;
        buf[2] = 26;
        for (n = 0; n < 13; n++) {
            buf[n + 3] = client().settings.pdata.desc[n + 26];
        }
        break;
    case 9:
        buf[1] = 1;
        buf[2] = 39;
        for (n = 0; n < 13; n++) {
            buf[n + 3] = client().settings.pdata.desc[n + 39];
        }
        break;
    case 10:
        buf[1] = 1;
        buf[2] = 52;
        for (n = 0; n < 13; n++) {
            buf[n + 3] = client().settings.pdata.desc[n + 52];
        }
        break;
    case 11:
        buf[1] = 1;
        buf[2] = 65;
        for (n = 0; n < 13; n++) {
            buf[n + 3] = client().settings.pdata.desc[n + 65];
        }
        break;

    case 12:
        buf[1] = 2;
        buf[2] = 0;
        for (n = 0; n < 13; n++) {
            buf[n + 3] = client().settings.pdata.desc[n + 78];
        }
        break;
    case 13:
        buf[1] = 2;
        buf[2] = 13;
        for (n = 0; n < 13; n++) {
            buf[n + 3] = client().settings.pdata.desc[n + 91];
        }
        break;
    case 14:
        buf[1] = 2;
        buf[2] = 26;
        for (n = 0; n < 13; n++) {
            buf[n + 3] = client().settings.pdata.desc[n + 104];
        }
        break;
    case 15:
        buf[1] = 2;
        buf[2] = 39;
        for (n = 0; n < 13; n++) {
            buf[n + 3] = client().settings.pdata.desc[n + 117];
        }
        break;
    case 16:
        buf[1] = 2;
        buf[2] = 52;
        for (n = 0; n < 13; n++) {
            buf[n + 3] = client().settings.pdata.desc[n + 130];
        }
        break;
    case 17:
        buf[1] = 2;
        buf[2] = 65;
        for (n = 0; n < 13; n++) {
            buf[n + 3] = client().settings.pdata.desc[n + 143];
        }
        client().settings.pdata.changed = 0;
        client().settings.save();
        xlog(1, "Transfer done.");
        break;
    }
    client().net.send(buf);
    client().net.opt_step++;
}

void cmd_exit(void)
{
    if (client().logout.do_exit || !client().logout.maynotquit) {
        app().quit = 1;
        return;
    }
    if (!client().logout.firstquit) {
        xlog(0, " ");
        xlog(0, "Leaving the game without entering a tavern will make you lose money and possibly life. Click again if "
                "you still want to leave the hard way.");
        xlog(0, "A tavern is located west of the Temple of Skua (the starting point).");
        client().logout.firstquit = 1;
        return;
    }

    if (!client().logout.wantquit) {
        client().commands.exit_game();
        client().logout.wantquit = 1;
        xlog(0, " ");
        xlog(0, "Exit request acknowledged. Please wait for server to enter exit state.");
    }
}

void engine(void)
{
    int tmp, tick, init = 0;
    int step = 0, skip = 0, lookstep = 0, optstep = 0, skipinrow = 0, panic, xtimer = 0;
    unsigned int t;

    reset_skill_order();

    app().init_done = 1;

    t = app().platform->ticks_ms();

    while (!app().quit) {
        do_msg();
        if (client().logout.wantquit && client().logout.maynotquit) {
            client().logout.maynotquit--;
        }

        if ((client().world.ticker & 15) == 0) {
            client().commands.ctick(client().world.ticker);
        }

        if (step++ > 16) {
            client().frames.pskip = 100.0 * (float)skip / (float)client().frames.frame;
            client().frames.pidle = 100.0 * (float)client().frames.idle / (float)client().frames.xtime;
            skip = client().frames.frame = 0;
            client().frames.idle = client().frames.xtime = 0;
            step = 0;
        }

        client().frames.frame++;

        lookstep++;
        if (client().world.lookat && lookstep > QSIZE * 3) {
            if (client().world.lookat >= client().world.lookmax ||
                client().world.looks[client().world.lookat].known == 0) {
                client().commands.autolook(client().world.lookat);
            }
            client().world.lookat = 0;
            lookstep = 0;
        }

        if (client().screen.look_timer) {
            client().screen.look_timer--;
        } else {
            client().world.show_look = 0;
        }

        if (client().world.show_shop && lookstep > QSIZE) {
            client().commands.look_quiet(client().world.shop.nr);
            lookstep = 0;
        }

        optstep++;
        if (optstep > 4 && client().settings.pdata.changed) {
            send_opt();
            optstep = 0;
        }

        if (client().frames.xtime > 0) {
            xtimer--;
        }

        if (client().input.xmove && xtimer < 1) {
            switch (client().input.xmove) {
            case 1:
                client().commands.move_quiet(client().world.map[10 + TILEX * 17].x,
                                             client().world.map[10 + TILEX * 17].y);
                break;
            case 3:
                client().commands.move_quiet(client().world.map[24 + TILEX * 17].x,
                                             client().world.map[24 + TILEX * 17].y);
                break;
            case 2:
                client().commands.move_quiet(client().world.map[17 + TILEX * 10].x,
                                             client().world.map[17 + TILEX * 10].y);
                break;
            case 4:
                client().commands.move_quiet(client().world.map[17 + TILEX * 24].x,
                                             client().world.map[17 + TILEX * 24].y);
                break;
            }
            xtimer = 4;
        }

        panic = 0;
        do {
            do_msg();
            tmp = client().net.receive();
            panic++;
        } while (tmp && panic < 8192);

        tmp = client().net.apply_tick();
        if (tmp) {
            init = 1;
        }
        if (client().logout.do_exit) {
            init = 0;
        }

        do_msg();

        if (client().screen.noshop > 0) {
            client().screen.noshop--;
            client().world.show_shop = 0;
        }
        if (t > app().platform->ticks_ms() || skipinrow > 100) // display frame only if we've got enough time
        {
            eng_display(init);
            eng_flip(t);
            skipinrow = 0;
        } else {
            skip++;
            skipinrow++;
        }

        do_msg();

        if (client().net.t_size) {
            tick = TICK * QSIZE / client().net.t_size;
        } else {
            tick = TICK;
        }

        t += tick;
        client().frames.ttime += tick;
        client().frames.xtime += tick;
    }
}
