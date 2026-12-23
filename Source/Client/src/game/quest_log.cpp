/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/*
 * The quest log (quest_log.h): what the server tells of it, its lines, its mouse.
 */
#include "core/compat.h"
#include "Common/ranks.h"
#include "core/common.h"
#include "core/client.h"
#include "game/layout.h"
#include "game/mouse.h"
#include "game/quest_log.h"
#include "app/client_root.h"

#include <algorithm>

static constexpr size_t MOST_ENTRIES = 100; /* the server sends far fewer */

std::vector<QuestLogLine> quest_lines(const merc_QuestLine *lines, unsigned count)
{
    std::vector<QuestLogLine> out;

    for (unsigned n = 0; n < count; n++) {
        out.push_back({lines[n].text, lines[n].have, lines[n].need, (int)(lines[n].sprite & 0xffff)});
    }
    return out;
}

color_t quest_colour(int rank)
{
    const int above = rank - Ranks::rank_of(client().world.pl.points_tot);

    return above >= 4    ? rgb(255, 60, 40)
           : above >= 2  ? rgb(255, 150, 50)
           : above >= -1 ? rgb(250, 220, 70)
           : above >= -4 ? rgb(90, 210, 90)
                         : rgb(150, 150, 150);
}

void QuestLog::received(const merc_QuestLogEntry &m)
{
    std::erase_if(entries_, [&m](const QuestLogEntry &e) { return e.quest == m.quest; });
    if (!m.gone && entries_.size() < MOST_ENTRIES) {
        QuestLogEntry e{m.quest, m.title, (int)std::min<uint32_t>(m.rank, RANKS - 1), m.ready,
                        quest_lines(m.line, m.line_count)};
        const auto before = [](const QuestLogEntry &a, const QuestLogEntry &b) {
            return a.rank != b.rank ? a.rank < b.rank : a.quest < b.quest;
        };

        entries_.insert(std::upper_bound(entries_.begin(), entries_.end(), e, before), e);
    }
    scroll(0);
}

const QuestLogEntry *QuestLog::find(unsigned quest) const
{
    const auto at = std::find_if(entries_.begin(), entries_.end(), [quest](const auto &e) { return e.quest == quest; });

    return at == entries_.end() ? nullptr : &*at;
}

std::vector<QuestLog::Row> QuestLog::rows() const
{
    std::vector<Row> out;

    for (const QuestLogEntry &e : entries_) {
        out.push_back({e.title + (e.ready ? " (done)" : ""), quest_colour(e.rank), e.quest, true});
        for (const QuestLogLine &l : e.lines) {
            const bool done = l.have >= l.need;

            out.push_back({" " + l.text + " " + std::to_string(l.have) + "/" + std::to_string(l.need),
                           done ? rgb(150, 150, 150) : rgb(225, 215, 190), e.quest, false});
        }
    }
    if (out.empty()) {
        out.push_back({"You have no quests.", rgb(150, 150, 150), 0, false});
        out.push_back({"Look at someone with a \"!\".", rgb(150, 150, 150), 0, false});
    }
    return out;
}

void QuestLog::scroll(int by)
{
    first_ = max(0, min((int)rows().size() - client().layout.quest_rows, first_ + by));
}

int QuestLog::mouse(int x, int y, int state)
{
    const ui_rect &p = client().layout.panels[UI_QUESTS];

    hover = 0;
    if (!p.has(x, y)) {
        return 0;
    }
    const std::vector<Row> all = rows();
    const int line = (y - p.y - 4) / QUEST_ROW_H, n = first_ + line;

    if (y >= p.y + 4 && line < client().layout.quest_rows && n < (int)all.size() && all[(size_t)n].quest) {
        hover = all[(size_t)n].quest;
        client().input.cursor_type = CT_TAKE;
        if (state == MS_LB_UP) {
            client().commands.quest(merc_QuestAct_Action_READ, hover, 0, 0);
        }
    }
    return 1;
}
