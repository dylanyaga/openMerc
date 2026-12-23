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
#include <string.h>
#include "core/common.h"
#include "core/client.h"
#include "gfx/render.h"
#include "game/layout.h"
#include "game/panel_draw.h"
#include "game/quest_marks.h"
#include "game/quest_page.h"
#include "app/client_root.h"

static void draw_button(const QuestPage::Button &b)
{
    const bool lit = b.at.has(client().input.mouse_x, client().input.mouse_y);
    TextStyle style;

    ui_draw_navy_box(b.at.x, b.at.y, b.at.w, b.at.h);
    style.color = lit ? rgb(255, 255, 255) : rgb(250, 215, 90);
    ui_text(b.at.x + (b.at.w - 6 * (int)strlen(b.label)) / 2, b.at.y + 5, 1, style, b.label);
}

static void draw_row(const QuestPage &page, const QuestPage::Row &r, const ui_rect &body)
{
    const int y = body.y + r.y - page.scrolled();
    const bool lit = (r.quest || r.choice >= 0) &&
                     ui_rect{body.x, y, body.w, r.h}.has(client().input.mouse_x, client().input.mouse_y);
    const int text_y = r.icon || r.choice >= 0 || r.quest ? y + (r.h - 9) / 2 : y;
    int x = body.x;
    TextStyle style;

    if (r.choice >= 0) {
        app().renderer->showbox(x, y, body.w, r.h - 2,
                                r.choice == page.chosen() ? COL_YELLOW
                                : lit                     ? rgb(200, 190, 160)
                                                          : rgb(90, 80, 60));
        x += 6;
    }
    if (r.mark != merc_QuestMark_QUEST_NONE) {
        style.color = quest_mark_colour(r.mark);
        style.scale = 2;
        ui_text(x, y, 1, style, quest_mark_text(r.mark));
        x += 18;
        style = {};
    }
    if (r.icon) {
        app().renderer->icon(r.icon, x, y);
        x += 40;
    }
    style.color = lit ? rgb(255, 255, 255) : r.colour;
    style.scale = r.scale;
    ui_text(x, text_y, 1, style, r.text.c_str());
}

static void draw_quest_page(void)
{
    const QuestPage &page = client().quest_page;
    const ui_rect &p = client().layout.panels[UI_QUEST];
    const ui_rect body = page.body(), cross = page.close_rect();
    const color_t line = rgb(186, 165, 62);

    ui_draw_box(p.x, p.y + UI_TITLE_H - 2, p.w, p.h - UI_TITLE_H + 2);
    ui_title(p.x, p.y, p.w, page.npc().c_str());
    for (int n = 0; n < 9; n++) { /* a cross, as on the windows' title bars */
        app().renderer->fillrect(cross.x + 1 + n, cross.y + 2 + n, 2, 1, line);
        app().renderer->fillrect(cross.x + 9 - n, cross.y + 2 + n, 2, 1, line);
    }
    for (const QuestPage::Row &r : page.rows()) { /* only whole rows: nothing is cut at the edges */
        if (r.y >= page.scrolled() && r.y + r.h <= page.scrolled() + body.h) {
            draw_row(page, r, body);
        }
    }
    if (page.height() > body.h) { /* how much there is, and where in it */
        const int all = page.height(), bar = max(16, body.h * body.h / all);
        const int at = (body.h - bar) * page.scrolled() / max(1, all - body.h);

        app().renderer->fillrect(p.x + p.w - 9, body.y, 3, body.h, rgb(40, 20, 15));
        app().renderer->fillrect(p.x + p.w - 9, body.y + at, 3, bar, line);
    }
    for (const QuestPage::Button &b : page.buttons()) {
        draw_button(b);
    }
}

static int quest_page_mouse(int x, int y, int state)
{
    return client().quest_page.mouse(x, y, state);
}

static bool quest_page_open(void)
{
    return client().quest_page.open();
}

const Panel quest_page_panel = {UI_QUEST, quest_page_mouse, draw_quest_page, quest_page_open};
