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
 * The quests on the screen: the window that opens at an NPC (game/quest_page.h), the quest log (game/quest_log.h),
 * and what the player's clicks on them ask the server for. What the server says arrives as messages.
 */
#include "doctest.h"
#include "game_scene.h"
#include "known_sprites.h"

#include "app/screen.h"

#include "Common/envelope.h"
#include "Common/proto_text.h"
#include "Common/ranks.h"
#include "game/quest_log.h"
#include "game/quest_marks.h"
#include "game/quest_page.h"
#include "net/server_packets.h"

namespace {

constexpr unsigned NPC = 25;

template <class Fill> void says(pb_size_t tag, Fill fill)
{
    merc_Envelope e = merc_Envelope_init_zero;
    unsigned char buf[ENVELOPE_HEADER + ENVELOPE_MAX];

    e.which_body = tag;
    fill(e.body);
    REQUIRE(envelope_encode(e, SV_PROTO, buf, sizeof buf));
    sv_cmd(buf);
}

struct Gift {
    int kind; /* merc_QuestGift_Kind, or one nobody knows */
    unsigned amount;
    const char *name;
    unsigned sprite;
    bool choice;
};

/* a quest to read, as the server sends one */
void page(unsigned quest, unsigned cn, int mark, const std::vector<Gift> &gifts = {},
          const std::string &text = "Kill the rats.")
{
    says(merc_Envelope_quest_page_tag, [&](auto &b) {
        b.quest_page.quest = quest;
        b.quest_page.cn = cn;
        put_text(b.quest_page.npc, "Jamil");
        put_text(b.quest_page.title, "Rats");
        b.quest_page.rank = 2;
        b.quest_page.mark = (merc_QuestMark)mark;
        b.quest_page.line_count = 1;
        b.quest_page.line[0] = {"Rats killed", 1, 8};
    });
    if (!gifts.empty()) {
        says(merc_Envelope_quest_gifts_tag, [&](auto &b) {
            b.quest_gifts.quest = quest;
            for (const Gift &g : gifts) {
                merc_QuestGift &out = b.quest_gifts.gift[b.quest_gifts.gift_count++];

                out.kind = (merc_QuestGift_Kind)g.kind;
                out.amount = g.amount;
                put_text(out.name, g.name);
                out.sprite = g.sprite;
                out.choice = g.choice;
            }
        });
    }
    constexpr size_t PIECE = 400;

    for (size_t at = 0; at == 0 || at < text.size(); at += PIECE) {
        says(merc_Envelope_quest_text_tag, [&](auto &b) {
            b.quest_text.quest = quest;
            put_text(b.quest_text.text, text.substr(at, PIECE).c_str());
            b.quest_text.more = at + PIECE < text.size();
        });
    }
}

void entry(unsigned quest, const char *title, unsigned rank, unsigned have, unsigned need)
{
    says(merc_Envelope_quest_log_entry_tag, [&](auto &b) {
        b.quest_log_entry.quest = quest;
        put_text(b.quest_log_entry.title, title);
        b.quest_log_entry.rank = rank;
        b.quest_log_entry.ready = have >= need;
        b.quest_log_entry.line_count = 1;
        b.quest_log_entry.line[0] = {"Killed", have, need};
    });
}

void gone(unsigned quest)
{
    says(merc_Envelope_quest_log_entry_tag, [&](auto &b) {
        b.quest_log_entry.quest = quest;
        b.quest_log_entry.gone = true;
    });
}

void click(const ui_rect &r)
{
    mouse(r.x + r.w / 2, r.y + r.h / 2, MS_LB_DOWN);
    mouse(r.x + r.w / 2, r.y + r.h / 2, MS_LB_UP);
}

/* clicks the button of the quest window with this label */
void press(const std::string &label)
{
    for (const QuestPage::Button &b : client().quest_page.buttons()) {
        if (b.label == label) {
            click(b.at);
            return;
        }
    }
    FAIL("no button ", label);
}

/* where a row of the quest window is drawn */
ui_rect place_of(const QuestPage::Row &r)
{
    const ui_rect body = client().quest_page.body();

    return {body.x, body.y + r.y - client().quest_page.scrolled(), body.w, r.h};
}

const QuestPage::Row &row_with(const std::string &text)
{
    for (const QuestPage::Row &r : client().quest_page.rows()) {
        if (r.text.find(text) != std::string::npos) {
            return r;
        }
    }
    FAIL("no row with ", text);
    return client().quest_page.rows().front();
}

void draw(GameScene &s)
{
    s.rr.forget();
    quest_page_panel.draw();
}

} // namespace

TEST_CASE("quest window: it opens when all of the quest has arrived, and shows it")
{
    GameScene s;
    same_numbers({101});

    says(merc_Envelope_quest_page_tag, [](auto &b) { b.quest_page.quest = 7; });
    CHECK_FALSE(client().quest_page.open());
    CHECK_FALSE(quest_page_panel.is_active());
    page(7, NPC, merc_QuestMark_QUEST_OFFERED,
         {{merc_QuestGift_Kind_EXPERIENCE, 60, "", 0, false},
          {merc_QuestGift_Kind_GOLD, 1250, "", 0, false},
          {merc_QuestGift_Kind_GOLD, 50, "", 0, false},
          {merc_QuestGift_Kind_ITEM, 2, "Potion", 101, false},
          {merc_QuestGift_Kind_SKILL, 0, "Bartering", 0, false}});
    REQUIRE(client().quest_page.open());
    CHECK(quest_page_panel.is_active());
    draw(s);
    for (const char *text :
         {"Jamil", "Rats", "Suggested rank: Lance Corporal", "Kill the rats.", "To do", "- Rats killed (8)", "You get",
          "60 experience", "12G 50S", "50S", "2 x Potion", "You learn Bartering", "Accept", "Decline"}) {
        INFO(std::string(text));
        CHECK(s.rr.shows(text));
    }
    CHECK_FALSE(s.rr.shows("And one of these")); /* nothing to choose */
    CHECK(row_with("Rats").scale == 2);          /* the title is large, and the rank tells how hard it is */
    CHECK(row_with("Suggested rank").colour == quest_colour(2));
    REQUIRE(s.rr.sprites.size() == 1);
    CHECK(s.rr.sprites[0][0] == 101);
}

TEST_CASE("quest window: an item to get is shown with its picture, on offer and under way")
{
    GameScene s;
    same_numbers({16875});

    for (const merc_QuestMark mark : {merc_QuestMark_QUEST_OFFERED, merc_QuestMark_QUEST_UNDERWAY}) {
        says(merc_Envelope_quest_page_tag, [mark](auto &b) {
            b.quest_page.quest = 7;
            b.quest_page.cn = NPC;
            b.quest_page.mark = mark;
            b.quest_page.line_count = 2;
            b.quest_page.line[0] = {"Golden amulet", 0, 1, 16875};
            b.quest_page.line[1] = {"Rats killed", 0, 8, 0};
        });
        says(merc_Envelope_quest_text_tag, [](auto &b) { b.quest_text.quest = 7; });
        draw(s);
        REQUIRE(s.rr.sprites.size() == 1);
        CHECK(s.rr.sprites[0][0] == 16875);
        CHECK(s.rr.shows(mark == merc_QuestMark_QUEST_OFFERED ? "Golden amulet" : "Golden amulet 0/1"));
        CHECK(row_with("Rats killed").icon == 0);
        CHECK(row_with("Rats killed").y >= row_with("Golden amulet").y + 34); /* below the picture */
    }
}

TEST_CASE("quest window: a reward that only has a name is shown by it, with a picture if there is one")
{
    GameScene s;
    same_numbers({101});

    page(7, NPC, merc_QuestMark_QUEST_OFFERED,
         {{merc_QuestGift_Kind_OTHER, 0, "Luck", 0, false},
          {merc_QuestGift_Kind_OTHER, 0, "Strong magic", 101, false}});
    draw(s);
    CHECK(s.rr.shows("Luck"));
    CHECK(s.rr.shows("Strong magic"));
    REQUIRE(s.rr.sprites.size() == 1);
    CHECK(s.rr.sprites[0][0] == 101);
    CHECK(row_with("Luck").icon == 0);
}

TEST_CASE("quest window: the pieces of another quest's text are not taken for this one's")
{
    GameScene s;

    says(merc_Envelope_quest_text_tag, [](auto &b) { b.quest_text.quest = 7; }); /* of no page */
    CHECK_FALSE(client().quest_page.open());
    says(merc_Envelope_quest_page_tag, [](auto &b) { b.quest_page.quest = 7; });
    says(merc_Envelope_quest_text_tag, [](auto &b) { b.quest_text.quest = 8; });
    CHECK_FALSE(client().quest_page.open());
}

TEST_CASE("quest window: the buttons ask the server for what they say")
{
    GameScene s;

    page(7, NPC, merc_QuestMark_QUEST_OFFERED);
    press("Accept");
    CHECK(s.sent() == "accept quest 7 at 25");
    CHECK(client().quest_page.open()); /* the server closes it, or shows the next */
    press("Decline");
    CHECK(s.sent() == "");
    CHECK_FALSE(client().quest_page.open());

    page(7, NPC, merc_QuestMark_QUEST_READY);
    press("Complete");
    CHECK(s.sent() == "complete quest 7 at 25");
    page(7, NPC, merc_QuestMark_QUEST_UNDERWAY);
    CHECK(client().quest_page.buttons().size() == 1);
    press("Goodbye");
    CHECK(s.sent() == "");
    CHECK_FALSE(client().quest_page.open());
}

TEST_CASE("quest window: a quest in the log is given up at the second click only")
{
    GameScene s;

    page(7, 0, merc_QuestMark_QUEST_UNDERWAY);
    press("Give up");
    CHECK(s.sent() == "");
    press("Really?");
    CHECK(s.sent() == "abandon quest 7 at 0");
    page(7, 0, merc_QuestMark_QUEST_UNDERWAY); /* asked again for the next one */
    press("Give up");
    CHECK(s.sent() == "");
}

TEST_CASE("quest window: of the rewards to choose from the one clicked is asked for, when the quest is done")
{
    GameScene s;
    const std::vector<Gift> gifts = {{merc_QuestGift_Kind_GOLD, 100, "", 0, false},
                                     {merc_QuestGift_Kind_ITEM, 1, "Hat", 11, true},
                                     {merc_QuestGift_Kind_ITEM, 1, "Coat", 12, true}};

    page(7, NPC, merc_QuestMark_QUEST_OFFERED, gifts);
    click(place_of(row_with("Coat")));
    CHECK(client().quest_page.chosen() == -1); /* too early */
    page(7, NPC, merc_QuestMark_QUEST_READY, gifts);
    press("Complete");
    CHECK(s.sent() == ""); /* nothing chosen yet */
    click(place_of(row_with("1G")));
    CHECK(client().quest_page.chosen() == -1); /* he gets that anyway */
    click(place_of(row_with("Coat")));
    CHECK(client().quest_page.chosen() == 1);
    CHECK(row_with("And one of these").y < row_with("Coat").y);
    press("Complete");
    CHECK(s.sent() == "complete quest 7 at 25 choosing 1");
    page(7, NPC, merc_QuestMark_QUEST_READY, gifts); /* shown again: he chooses again */
    CHECK(client().quest_page.chosen() == -1);
}

TEST_CASE("quest window: a list of several, each marked, opens the one clicked")
{
    GameScene s;

    says(merc_Envelope_quest_list_tag, [](auto &b) {
        b.quest_list.cn = NPC;
        put_text(b.quest_list.npc, "Jamil");
        b.quest_list.row_count = 2;
        b.quest_list.row[0] = {7, "Rats", 0, merc_QuestMark_QUEST_READY};
        b.quest_list.row[1] = {8, "More rats", 1, merc_QuestMark_QUEST_OFFERED};
    });
    REQUIRE(client().quest_page.open());
    draw(s);
    CHECK(s.rr.shows("Jamil"));
    CHECK(s.rr.shows("Rats"));
    CHECK(s.rr.shows("?"));
    CHECK(s.rr.shows("!"));
    CHECK(row_with("Rats").colour == quest_colour(0));
    CHECK(row_with("More rats").colour == quest_colour(1));
    click(place_of(row_with("More rats")));
    CHECK(s.sent() == "read quest 8 at 25");
}

void keeper_has(unsigned quests)
{
    says(merc_Envelope_quest_list_tag, [&](auto &b) {
        b.quest_list.cn = NPC;
        b.quest_list.shop = true;
        put_text(b.quest_list.npc, "Brunhild");
        b.quest_list.row_count = (pb_size_t)quests;
        for (unsigned n = 0; n < quests; n++) {
            b.quest_list.row[n] = {7 + n, "Rats", 0, merc_QuestMark_QUEST_OFFERED};
        }
    });
}

TEST_CASE("quest window: a shopkeeper with quests asks first, and Shop asks the server for the shop")
{
    GameScene s;

    client().world.show_shop = 1;
    keeper_has(1);
    CHECK(client().world.show_shop == 0);
    draw(s);
    CHECK(s.rr.shows("What can I do for you?"));
    CHECK(s.rr.shows("Shop"));
    CHECK(s.rr.shows("Quests"));
    CHECK_FALSE(s.rr.shows("Rats"));
    press("Shop");
    CHECK(s.sent() == "shop at 25");
    CHECK_FALSE(client().quest_page.open());
}

TEST_CASE("quest window: a shopkeeper's one quest is read at once, of several there is a list")
{
    GameScene s;

    keeper_has(1);
    press("Quests");
    CHECK(s.sent() == "read quest 7 at 25");

    keeper_has(2);
    press("Quests");
    CHECK(s.sent() == "");
    draw(s);
    CHECK(s.rr.shows("Rats"));
    press("Goodbye");
    CHECK_FALSE(client().quest_page.open());
}

TEST_CASE("quest window: a mark or a reward this client does not know does no harm")
{
    GameScene s;

    says(merc_Envelope_quest_list_tag, [](auto &b) {
        b.quest_list.cn = NPC;
        b.quest_list.row_count = 2;
        b.quest_list.row[0] = {7, "Rats", 0, (merc_QuestMark)99};
        b.quest_list.row[1] = {8, "Bats", 0, (merc_QuestMark)-1};
    });
    CHECK(row_with("Rats").mark == merc_QuestMark_QUEST_NONE);
    CHECK(row_with("Bats").mark == merc_QuestMark_QUEST_NONE);
    draw(s);
    page(7, NPC, 99, {{99, 5, "Something", 0, false}});
    REQUIRE(client().quest_page.open());
    draw(s);
    CHECK(s.rr.shows("Rats"));
}

TEST_CASE("quest window: the server closes the one at its NPC and no other")
{
    GameScene s;
    const auto close_at = [](unsigned cn) {
        says(merc_Envelope_quest_list_tag, [cn](auto &b) { b.quest_list.cn = cn; });
    };

    page(7, NPC, merc_QuestMark_QUEST_OFFERED);
    close_at(NPC + 1);
    CHECK(client().quest_page.open());
    close_at(NPC);
    CHECK_FALSE(client().quest_page.open());
    page(7, 0, merc_QuestMark_QUEST_UNDERWAY); /* read in the log */
    close_at(0);
    CHECK(client().quest_page.open());
}

TEST_CASE("quest window: the server closes the shop at its NPC too, and no other")
{
    GameScene s;
    const auto close_at = [](unsigned cn) {
        says(merc_Envelope_quest_list_tag, [cn](auto &b) { b.quest_list.cn = cn; });
    };

    client().world.show_shop = 1;
    client().world.shop.nr = NPC;
    close_at(NPC + 1);
    CHECK(client().world.show_shop == 1);
    close_at(NPC);
    CHECK(client().world.show_shop == 0);
}

TEST_CASE("quest window: Escape and the cross close it; closed it takes no clicks")
{
    GameScene s;

    page(7, NPC, merc_QuestMark_QUEST_OFFERED);
    const ui_rect at = client().layout.panels[UI_QUEST];
    CHECK(ui_over_panel(at.x + 5, at.y + 40));
    click({at.x + 60, at.y + 60, 1, 1}); /* on the page: the character does not walk */
    CHECK(s.sent() == "");
    click(client().quest_page.close_rect());
    CHECK_FALSE(client().quest_page.open());
    CHECK_FALSE(ui_over_panel(at.x + 5, at.y + 40));

    page(7, NPC, merc_QuestMark_QUEST_OFFERED);
    GameScreen().key_down(VK_ESCAPE);
    CHECK_FALSE(client().quest_page.open());
}

TEST_CASE("quest window: a long text is wrapped at words, stays on the canvas and scrolls to its end")
{
    std::string text;
    for (int n = 0; n < 400; n++) {
        text += "word" + std::to_string(n) + " ";
    }
    text += "\n\n" + std::string(70, 'x'); /* a word wider than the window is cut */

    for (const auto &size : {std::pair{1024, 768}, std::pair{1920, 1080}}) {
        GameScene s;

        modern(size.first, size.second);
        page(7, NPC, merc_QuestMark_QUEST_OFFERED, {}, text);
        const ui_rect at = client().layout.panels[UI_QUEST], body = client().quest_page.body();
        CHECK(at.y >= 0);
        CHECK(at.y + at.h <= size.second);
        REQUIRE(client().quest_page.height() > body.h);
        std::string all;
        for (const QuestPage::Row &r : client().quest_page.rows()) {
            CHECK((int)r.text.size() * 6 * r.scale <= body.w);
            all += r.text + " ";
        }
        CHECK(all.find("word0 word1 ") != std::string::npos);
        for (int n = 0; n < 400; n++) { /* no word is cut, none is left out */
            CHECK(all.find(" word" + std::to_string(n) + " ") != std::string::npos);
        }
        CHECK(all.find("  word") == std::string::npos); /* and no line begins with a blank */
        draw(s);
        CHECK_FALSE(s.rr.shows("- Rats killed (8)"));
        client().input.mx = body.x + 5;
        client().input.my = body.y + 5;
        for (int n = 0; n < 40; n++) {
            GameScreen().wheel(-1);
        }
        CHECK(client().quest_page.scrolled() == client().quest_page.height() - body.h);
        draw(s);
        CHECK(s.rr.shows("- Rats killed (8)"));
        GameScreen().wheel(1);
        CHECK(client().quest_page.scrolled() < client().quest_page.height() - body.h);
        page(8, NPC, merc_QuestMark_QUEST_OFFERED, {}, text);
        CHECK(client().quest_page.scrolled() == 0); /* another quest begins at its top */
    }
}

TEST_CASE("quest window: it stays in the middle when the canvas changes")
{
    GameScene s;

    page(7, NPC, merc_QuestMark_QUEST_OFFERED);
    layout_modern(1280, 800);
    const ui_rect at = client().layout.panels[UI_QUEST];
    CHECK(at.x + at.w / 2 == 640);
    CHECK(at.y + at.h / 2 == 400);
}

TEST_CASE("quest log: the quests by rank, with what is done, and each change")
{
    GameScene s;

    CHECK(client().quest_log.rows().size() == 2); /* that there are none, and how to get one */
    entry(9, "Ghosts", 3, 0, 2);
    entry(4, "Rats", 1, 3, 8);
    entry(2, "Bats", 3, 0, 1);
    REQUIRE(client().quest_log.all().size() == 3);
    CHECK(client().quest_log.all()[0].quest == 4);
    CHECK(client().quest_log.all()[1].quest == 2);
    CHECK(client().quest_log.all()[2].quest == 9);
    ui_set_closed(W_QUESTS, false);
    quest_log_panel.draw();
    CHECK(s.rr.shows("Rats"));
    CHECK(s.rr.shows(" Killed 3/8"));
    entry(4, "Rats", 1, 8, 8);
    s.rr.forget();
    quest_log_panel.draw();
    CHECK(s.rr.shows("Rats (done)"));
    CHECK(s.rr.shows(" Killed 8/8"));
    CHECK(client().quest_log.all().size() == 3);
    gone(4);
    CHECK(client().quest_log.find(4) == nullptr);
    CHECK(client().quest_log.all().size() == 2);
}

TEST_CASE("quest log: a click on a quest reads it, also when the list is scrolled")
{
    GameScene s;

    for (unsigned n = 1; n <= 12; n++) {
        entry(n, ("Quest " + std::to_string(n)).c_str(), 0, 0, 1);
    }
    ui_set_closed(W_QUESTS, false);
    s.sent();
    const ui_rect at = client().layout.panels[UI_QUESTS];
    const auto click_line = [&at](int line) {
        click({at.x + 20, at.y + 4 + line * QUEST_ROW_H, 10, QUEST_ROW_H});
    };

    click_line(2);
    CHECK(s.sent() == "read quest 2 at 0");
    click_line(3); /* the line below the title is the quest's too */
    CHECK(s.sent() == "read quest 2 at 0");
    client().input.mx = at.x + 20;
    client().input.my = at.y + 20;
    GameScreen().wheel(-1);
    CHECK(client().quest_log.first_row() == 2);
    click_line(2);
    CHECK(s.sent() == "read quest 3 at 0");
    for (int n = 0; n < 20; n++) {
        GameScreen().wheel(-1);
    }
    CHECK(client().quest_log.first_row() == 24 - client().layout.quest_rows);
    for (unsigned n = 2; n <= 12; n++) { /* a shorter list is not scrolled past its end */
        gone(n);
    }
    CHECK(client().quest_log.first_row() == 0);
    click_line(9); /* nothing there */
    CHECK(s.sent() == "");
}

TEST_CASE("quest log: a page being read follows the log, and one read in the log goes with its quest")
{
    GameScene s;

    entry(7, "Rats", 1, 1, 8);
    page(7, 0, merc_QuestMark_QUEST_UNDERWAY);
    entry(7, "Rats", 1, 5, 8);
    CHECK(row_with("Killed").text == "- Killed 5/8");
    gone(3);
    CHECK(client().quest_page.open());
    gone(7);
    CHECK_FALSE(client().quest_page.open());
}

TEST_CASE("quest log: a new game begins without the last one's quests")
{
    GameScene s;

    entry(7, "Rats", 1, 1, 8);
    page(7, NPC, merc_QuestMark_QUEST_UNDERWAY);
    client().net.accepted = merc_LoginResult_init_zero;
    client().net.begin_game();
    CHECK(client().quest_log.all().empty());
    CHECK_FALSE(client().quest_page.open());
}

TEST_CASE("quest log: its window is closed until the Menu opens it")
{
    GameScene s;
    const ui_rect button = ui_menu_button_rect(W_QUESTS);

    CHECK(client().layout.windows[W_QUESTS].closed);
    CHECK(client().layout.panels[UI_QUESTS].w == 0);
    click(button);
    CHECK_FALSE(client().layout.windows[W_QUESTS].closed);
    CHECK(client().layout.panels[UI_QUESTS].w > 0);
}

TEST_CASE("quest log: a quest's colour tells how hard it is for the player")
{
    GameScene s;

    client().world.pl.points_tot = Ranks::start[5]; /* rank 6 */
    CHECK(quest_colour(6) == quest_colour(7));
    CHECK(quest_colour(6) == quest_colour(5));
    const color_t steps[] = {quest_colour(10), quest_colour(8), quest_colour(6), quest_colour(3), quest_colour(1)};
    for (size_t a = 0; a < std::size(steps); a++) {
        for (size_t b = 0; b < a; b++) {
            CHECK(steps[a] != steps[b]);
        }
    }
}

TEST_CASE("quest marks: what the server says stands on the tile, and nothing it can't mean")
{
    GameScene s;
    const auto mark = [](int m) {
        says(merc_Envelope_tiles_tag, [m](auto &b) {
            b.tiles.tile_count = 1;
            b.tiles.tile[0].index = 9;
            b.tiles.tile[0].has_ch_mark = true;
            b.tiles.tile[0].ch_mark = (merc_QuestMark)m;
        });
        return (int)client().world.map[9].ch_mark;
    };

    CHECK(mark(merc_QuestMark_QUEST_READY) == merc_QuestMark_QUEST_READY);
    CHECK(mark(77) == 0);
    CHECK(mark(-1) == 0);
    CHECK(std::string(quest_mark_text(merc_QuestMark_QUEST_OFFERED)) == "!");
    CHECK(std::string(quest_mark_text(merc_QuestMark_QUEST_READY)) == "?");
}
