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
 * The quest window (quest_page.h): what the server tells of it, its lines, its mouse.
 */
#include "core/compat.h"
#include "Common/envelope.h"
#include "Common/ranks.h"
#include "core/common.h"
#include "core/client.h"
#include "game/layout.h"
#include "game/mouse.h"
#include "game/quest_marks.h"
#include "game/quest_page.h"
#include "app/client_root.h"

#include <algorithm>

namespace {

constexpr int MARGIN = 14, LINE = 11; /* a line of text, and the space beside it */
constexpr size_t MOST_TEXT = 4000, MOST_GIFTS = 40;

constexpr color_t PAPER = rgb(228, 218, 190), HEADING = rgb(250, 215, 90), QUIET = rgb(160, 155, 140);

/* text cut into lines of so many characters, at spaces; an empty line stays one */
std::vector<std::string> wrap(const std::string &text, size_t fit)
{
    std::vector<std::string> out;
    size_t from = 0;

    while (from <= text.size()) {
        const size_t end = std::min(text.find('\n', from), text.size());

        do {
            size_t len = std::min(fit, end - from);

            if (from + len < end) { /* it goes on: back to the last space */
                const size_t space = text.rfind(' ', from + len);

                if (space != std::string::npos && space > from) {
                    len = space - from;
                }
            }
            out.push_back(text.substr(from, len));
            from += len;
            if (from < end && text[from] == ' ') {
                from++;
            }
        } while (from < end);
        from = end + 1;
    }
    return out;
}

bool offered(merc_QuestMark mark)
{
    return mark == merc_QuestMark_QUEST_OFFERED || mark == merc_QuestMark_QUEST_OFFERED_AGAIN;
}

} // namespace

void QuestPage::received(const merc_QuestList &m)
{
    if (!m.row_count) {
        if (shown_.what != What::nothing && shown_.cn && shown_.cn == m.cn) {
            close();
        }
        if (client().world.show_shop && (unsigned)client().world.shop.nr == m.cn) {
            client().world.show_shop = 0;
        }
        return;
    }
    Contents c;

    c.what = m.shop ? What::ask : What::list;
    if (m.shop) { /* one that is open from before would lie below the question */
        client().world.show_shop = 0;
    }
    c.cn = m.cn;
    c.npc = m.npc;
    for (unsigned n = 0; n < m.row_count; n++) {
        Row r;

        r.text = m.row[n].title;
        r.colour = quest_colour((int)std::min<uint32_t>(m.row[n].rank, RANKS - 1));
        r.quest = m.row[n].quest;
        r.mark = quest_mark_sent(m.row[n].mark);
        c.list.push_back(r);
    }
    show(std::move(c));
}

void QuestPage::received(const merc_QuestPage &m)
{
    coming_ = {};
    coming_.what = What::page;
    coming_.quest = m.quest;
    coming_.cn = m.cn;
    coming_.npc = m.npc;
    coming_.title = m.title;
    coming_.rank = (int)std::min<uint32_t>(m.rank, RANKS - 1);
    coming_.mark = quest_mark_sent(m.mark);
    coming_.lines = quest_lines(m.line, m.line_count);
}

void QuestPage::received(const merc_QuestGifts &m)
{
    if (coming_.what != What::page || coming_.quest != m.quest) {
        return;
    }
    for (unsigned n = 0; n < m.gift_count && coming_.gifts.size() < MOST_GIFTS; n++) {
        const merc_QuestGift &g = m.gift[n];

        coming_.gifts.push_back({sent_value(g.kind), g.amount, g.name, (int)(g.sprite & 0xffff), g.choice});
    }
}

void QuestPage::received(const merc_QuestText &m)
{
    if (coming_.what != What::page || coming_.quest != m.quest) {
        return;
    }
    if (coming_.text.size() < MOST_TEXT) {
        coming_.text += m.text;
    }
    if (!m.more) {
        show(std::move(coming_));
        coming_ = {};
    }
}

void QuestPage::log_changed(unsigned quest)
{
    if (shown_.what != What::page || shown_.quest != quest) {
        return;
    }
    if (const QuestLogEntry *e = client().quest_log.find(quest)) {
        shown_.lines = e->lines;
        build();
    } else if (!shown_.cn) { /* read in the log: it is not there any more */
        close();
    }
}

void QuestPage::show(Contents c)
{
    shown_ = std::move(c);
    scroll_ = 0;
    chosen_ = -1;
    sure_ = false;
    build();
}

void QuestPage::close()
{
    show({});
}

/* the page's rows, one below the other */
void QuestPage::build()
{
    constexpr size_t fit = (W - 2 * MARGIN) / 6;
    int y = 0;
    const auto add = [&](Row r, int h) {
        r.y = y;
        r.h = h;
        y += h;
        rows_.push_back(std::move(r));
    };
    const auto lines = [&](const std::string &text, color_t colour, int scale = 1) {
        for (const std::string &part : wrap(text, fit / (size_t)scale)) {
            Row r;

            r.text = part;
            r.colour = colour;
            r.scale = scale;
            add(r, LINE * scale);
        }
    };

    rows_.clear();
    if (shown_.what == What::ask) {
        lines("What can I do for you?", PAPER);
    } else if (shown_.what == What::list) {
        for (const Row &r : shown_.list) {
            add(r, 18);
        }
    } else if (shown_.what == What::page) {
        lines(shown_.title, HEADING, 2);
        lines(std::string("Suggested rank: ") + rank_name[shown_.rank], quest_colour(shown_.rank));
        y += LINE;
        lines(shown_.text, PAPER);
        if (!shown_.lines.empty()) {
            y += LINE;
            lines("To do", HEADING);
            for (const QuestLogLine &l : shown_.lines) {
                const std::string count = offered(shown_.mark)
                                                  ? (l.need > 1 ? " (" + std::to_string(l.need) + ")" : "")
                                                  : " " + std::to_string(l.have) + "/" + std::to_string(l.need);

                const color_t colour = l.have >= l.need && !offered(shown_.mark) ? QUIET : PAPER;

                if (l.sprite) { /* the item to get, as the rewards below are shown */
                    Row r;

                    r.text = l.text + count;
                    r.colour = colour;
                    r.icon = l.sprite;
                    add(r, 36);
                } else {
                    lines("- " + l.text + count, colour);
                }
            }
        }
        for (const bool choice : {false, true}) {
            int number = 0;

            for (const Gift &g : shown_.gifts) {
                if (g.choice != choice) {
                    continue;
                }
                if (!number) {
                    y += LINE;
                    lines(choice ? "And one of these" : "You get", HEADING);
                    y += 2;
                }
                Row r;

                switch (g.kind) {
                case merc_QuestGift_Kind_EXPERIENCE:
                    r.text = std::to_string(g.amount) + " experience";
                    break;
                case merc_QuestGift_Kind_GOLD:
                    r.text = (g.amount >= 100 ? std::to_string(g.amount / 100) + "G " : "") +
                             (g.amount % 100 ? std::to_string(g.amount % 100) + "S" : "");
                    break;
                case merc_QuestGift_Kind_ITEM:
                    r.text = (g.amount > 1 ? std::to_string(g.amount) + " x " : "") + g.name;
                    r.icon = g.sprite;
                    break;
                case merc_QuestGift_Kind_SKILL:
                    r.text = "You learn " + g.name;
                    break;
                default: /* OTHER, or one this client does not know */
                    r.text = g.name;
                    r.icon = g.sprite;
                    break;
                }
                r.colour = PAPER;
                r.choice = choice ? number : -1;
                number++;
                add(r, r.icon ? 36 : choice ? 18 : LINE + 1);
            }
        }
    }
    place();
}

int QuestPage::height() const
{
    return rows_.empty() ? 0 : rows_.back().y + rows_.back().h;
}

void QuestPage::place()
{
    Layout &l = client().layout;

    if (!open()) {
        l.panels[UI_QUEST] = {0, 0, 0, 0};
        return;
    }
    const int h = min(HEAD + 2 * 8 + height() + FOOT, min(480, l.canvas_h - 40));

    l.panels[UI_QUEST] = {(l.canvas_w - W) / 2, (l.canvas_h - h) / 2, W, h};
    scroll(0);
}

ui_rect QuestPage::body() const
{
    const ui_rect &p = client().layout.panels[UI_QUEST];

    return {p.x + MARGIN, p.y + HEAD + 8, p.w - 2 * MARGIN, p.h - HEAD - FOOT - 16};
}

ui_rect QuestPage::close_rect() const
{
    const ui_rect &p = client().layout.panels[UI_QUEST];

    return {p.x + p.w - 17, p.y + 5, 12, 13};
}

void QuestPage::scroll(int lines)
{
    scroll_ = max(0, min(height() - body().h, scroll_ + lines * LINE));
}

std::vector<QuestPage::Button> QuestPage::buttons() const
{
    const ui_rect &p = client().layout.panels[UI_QUEST];
    const ui_rect left = {p.x + 50, p.y + p.h - 26, 110, 18}, right = {p.x + p.w - 160, p.y + p.h - 26, 110, 18},
                  middle = {p.x + (p.w - 110) / 2, p.y + p.h - 26, 110, 18};
    const auto leave = [](const char *label, ui_rect at) {
        return Button{label, merc_QuestAct_Action_READ, true, at};
    };

    if (shown_.what == What::ask) {
        return {{"Shop", merc_QuestAct_Action_SHOP, false, left}, {"Quests", merc_QuestAct_Action_READ, false, right}};
    }
    if (shown_.what == What::list) {
        return {leave("Goodbye", middle)};
    }
    if (!shown_.cn) {
        return {{sure_ ? "Really?" : "Give up", merc_QuestAct_Action_ABANDON, false, left}, leave("Close", right)};
    }
    if (offered(shown_.mark)) {
        return {{"Accept", merc_QuestAct_Action_ACCEPT, false, left}, leave("Decline", right)};
    }
    if (shown_.mark == merc_QuestMark_QUEST_READY) {
        return {{"Complete", merc_QuestAct_Action_COMPLETE, false, left}, leave("Not now", right)};
    }
    return {leave("Goodbye", middle)};
}

void QuestPage::press(const Button &b)
{
    if (b.closes) {
        close();
        return;
    }
    if (b.action == merc_QuestAct_Action_SHOP) {
        client().commands.quest(b.action, 0, shown_.cn, 0);
        close();
        return;
    }
    if (shown_.what == What::ask) { /* the quests: one is read at once */
        if (shown_.list.size() == 1) {
            client().commands.quest(merc_QuestAct_Action_READ, shown_.list[0].quest, shown_.cn, 0);
        } else {
            Contents c = shown_;

            c.what = What::list;
            show(std::move(c));
        }
        return;
    }
    if (b.action == merc_QuestAct_Action_ABANDON && !sure_) { /* what was counted would be lost: asked once more */
        sure_ = true;
        return;
    }
    const bool to_choose =
            b.action == merc_QuestAct_Action_COMPLETE &&
            std::any_of(shown_.gifts.begin(), shown_.gifts.end(), [](const Gift &g) { return g.choice; });

    if (to_choose && chosen_ < 0) {
        xlog(1, "Choose one of the rewards first.");
        return;
    }
    client().commands.quest(b.action, shown_.quest, shown_.cn, (unsigned)max(0, chosen_));
}

int QuestPage::mouse(int x, int y, int state)
{
    const ui_rect &p = client().layout.panels[UI_QUEST];

    if (!open() || !p.has(x, y)) {
        return 0;
    }
    if (close_rect().has(x, y)) {
        if (state == MS_LB_UP) {
            close();
        }
        return 1;
    }
    for (const Button &b : buttons()) {
        if (b.at.has(x, y)) {
            client().input.cursor_type = CT_TAKE;
            if (state == MS_LB_UP) {
                press(b);
            }
            return 1;
        }
    }
    const ui_rect at = body();

    for (const Row &r : rows_) {
        const int top = at.y + r.y - scroll_;

        if ((r.choice < 0 && !r.quest) || !at.has(x, y) || y < top || y >= top + r.h) {
            continue;
        }
        client().input.cursor_type = CT_TAKE;
        if (state == MS_LB_UP) {
            if (r.quest) {
                client().commands.quest(merc_QuestAct_Action_READ, r.quest, shown_.cn, 0);
            } else if (shown_.mark == merc_QuestMark_QUEST_READY) {
                chosen_ = r.choice;
            }
        }
        return 1;
    }
    return 1;
}
