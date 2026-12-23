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
#include "core/common.h"
#include "core/client.h"
#include "gfx/render.h"
#include "game/layout.h"
#include "game/panel_draw.h"
#include "game/quest_log.h"
#include "app/client_root.h"

static void draw_quest_log(void)
{
    const Layout &l = client().layout;
    const QuestLog &log = client().quest_log;
    const std::vector<QuestLog::Row> rows = log.rows();
    const size_t fit = (size_t)max(1, (l.panels[UI_QUESTS].w - 12) / 6);

    for (int n = 0; n < l.quest_rows && log.first_row() + n < (int)rows.size(); n++) {
        const QuestLog::Row &r = rows[(size_t)(log.first_row() + n)];
        TextStyle style;

        style.color = r.title && r.quest == log.hover ? rgb(255, 255, 255) : r.colour;
        ui_text(PX(UI_QUESTS, 6), PY(UI_QUESTS, 5 + n * QUEST_ROW_H), 1, style, r.text.substr(0, fit).c_str());
    }
}

static int quest_log_mouse(int x, int y, int state)
{
    return client().quest_log.mouse(x, y, state);
}

const Panel quest_log_panel = {UI_QUESTS, quest_log_mouse, draw_quest_log};
